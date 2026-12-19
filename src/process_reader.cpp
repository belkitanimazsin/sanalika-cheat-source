#include "process_reader.hpp"
#include "offsets.hpp"

#include <TlHelp32.h>
#include <cstring>

namespace sanalika {

namespace {

[[nodiscard]] bool IsPlausibleWow64Ptr(std::uint32_t addr) noexcept {
    return addr >= 0x00010000u && addr < 0x7FFF0000u;
}

} // namespace

bool ProcessReader::Attach(const wchar_t* processName) {
    Detach();

    UniqueHandle snap(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    if (!snap.valid()) {
        return false;
    }

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD foundPid = 0;
    if (Process32FirstW(snap.handle, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, processName) == 0) {
                foundPid = pe.th32ProcessID;
                break;
            }
        } while (Process32NextW(snap.handle, &pe));
    }

    if (foundPid == 0) {
        return false;
    }

    bool canWrite = true;
    UniqueHandle proc(OpenProcess(
        PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION | PROCESS_QUERY_INFORMATION,
        FALSE,
        foundPid));
    if (!proc.valid()) {
        canWrite = false;
        proc.reset(OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, foundPid));
    }
    if (!proc.valid()) {
        return false;
    }

    UniqueHandle modSnap(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, foundPid));
    if (!modSnap.valid()) {
        return false;
    }

    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    std::uint32_t airBase = 0;
    std::uint32_t airSize = 0;
    if (Module32FirstW(modSnap.handle, &me)) {
        do {
            if (_wcsicmp(me.szModule, L"Adobe AIR.dll") == 0) {
                const auto base64 = reinterpret_cast<std::uintptr_t>(me.modBaseAddr);
                if (base64 <= 0xFFFFFFFFull) {
                    airBase = static_cast<std::uint32_t>(base64);
                    airSize = static_cast<std::uint32_t>(me.modBaseSize);
                }
                break;
            }
        } while (Module32NextW(modSnap.handle, &me));
    }

    if (airBase == 0 || airSize == 0) {
        return false;
    }

    pid_ = foundPid;
    proc_ = std::move(proc);
    airBase_ = airBase;
    airSize_ = airSize;
    airBuildMatches_ = (airSize == AirOffsets::kExpectedAirModuleSize);
    canWrite_ = canWrite;
    return true;
}

void ProcessReader::Detach() noexcept {
    proc_.reset();
    pid_ = 0;
    airBase_ = 0;
    airSize_ = 0;
    airBuildMatches_ = false;
    canWrite_ = false;
}

bool ProcessReader::IsAlive() const noexcept {
    if (!proc_.valid()) {
        return false;
    }
    DWORD exitCode = 0;
    if (!GetExitCodeProcess(proc_.handle, &exitCode)) {
        return false;
    }
    return exitCode == STILL_ACTIVE;
}

HWND ProcessReader::FindMainWindow() const noexcept {
    if (pid_ == 0) {
        return nullptr;
    }
    struct SearchCtx {
        DWORD pid;
        HWND found;
    } ctx{pid_, nullptr};

    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto* c = reinterpret_cast<SearchCtx*>(lp);
            DWORD winPid = 0;
            GetWindowThreadProcessId(hwnd, &winPid);
            if (winPid != c->pid) {
                return TRUE;
            }
            if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER) != nullptr) {
                return TRUE;
            }
            if (GetWindowTextLengthW(hwnd) <= 0) {
                return TRUE;
            }
            c->found = hwnd;
            return FALSE;
        },
        reinterpret_cast<LPARAM>(&ctx));

    return ctx.found;
}

bool ProcessReader::ReadBytes(std::uint32_t addr, void* out, std::size_t size) const noexcept {
    if (!proc_.valid() || out == nullptr || size == 0 || !IsPlausibleWow64Ptr(addr)) {
        return false;
    }
    SIZE_T bytesRead = 0;
    const BOOL ok = ReadProcessMemory(
        proc_.handle,
        reinterpret_cast<LPCVOID>(static_cast<std::uintptr_t>(addr)),
        out,
        size,
        &bytesRead);
    return ok != FALSE && bytesRead == size;
}

bool ProcessReader::WriteBytes(std::uint32_t addr, const void* data, std::size_t size) const noexcept {
    if (!proc_.valid() || !canWrite_ || data == nullptr || size == 0 || !IsPlausibleWow64Ptr(addr)) {
        return false;
    }
    SIZE_T bytesWritten = 0;
    const BOOL ok = WriteProcessMemory(
        proc_.handle,
        reinterpret_cast<LPVOID>(static_cast<std::uintptr_t>(addr)),
        data,
        size,
        &bytesWritten);
    return ok != FALSE && bytesWritten == size;
}

std::vector<std::uint32_t> ProcessReader::ScanPrivateU32(std::uint32_t needle, std::size_t maxResults) const {
    std::vector<std::uint32_t> results;
    if (!proc_.valid()) {
        return results;
    }

    std::uintptr_t addr = 0x10000;
    MEMORY_BASIC_INFORMATION mbi{};
    std::vector<std::uint8_t> buffer;

    while (addr < 0x7FFF0000u && results.size() < maxResults) {
        if (VirtualQueryEx(proc_.handle, reinterpret_cast<LPCVOID>(addr), &mbi, sizeof(mbi)) == 0) {
            break;
        }
        const bool readable = (mbi.State == MEM_COMMIT) &&
                              ((mbi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                                               PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE)) != 0) &&
                              ((mbi.Protect & PAGE_GUARD) == 0);
        if (readable && mbi.Type == MEM_PRIVATE && mbi.RegionSize <= 32u * 1024u * 1024u) {
            buffer.resize(mbi.RegionSize);
            SIZE_T bytesRead = 0;
            if (ReadProcessMemory(proc_.handle, mbi.BaseAddress, buffer.data(), mbi.RegionSize, &bytesRead) &&
                bytesRead >= 4) {
                for (std::size_t i = 0; i + 4 <= bytesRead; i += 4) {
                    std::uint32_t val = 0;
                    std::memcpy(&val, buffer.data() + i, sizeof(val));
                    if (val == needle) {
                        const auto hit = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + i;
                        results.push_back(static_cast<std::uint32_t>(hit));
                        if (results.size() >= maxResults) {
                            break;
                        }
                    }
                }
            }
        }
        addr = reinterpret_cast<std::uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    }
    return results;
}

} // namespace sanalika
