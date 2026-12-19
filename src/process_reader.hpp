#pragma once

#include <Windows.h>
#include <cstdint>
#include <string>
#include <vector>

namespace sanalika {

struct UniqueHandle {
    HANDLE handle = nullptr;

    UniqueHandle() = default;
    explicit UniqueHandle(HANDLE h) noexcept : handle(h) {}
    ~UniqueHandle() { reset(); }

    UniqueHandle(const UniqueHandle&) = delete;
    UniqueHandle& operator=(const UniqueHandle&) = delete;

    UniqueHandle(UniqueHandle&& other) noexcept : handle(other.handle) {
        other.handle = nullptr;
    }
    UniqueHandle& operator=(UniqueHandle&& other) noexcept {
        if (this != &other) {
            reset();
            handle = other.handle;
            other.handle = nullptr;
        }
        return *this;
    }

    void reset(HANDLE h = nullptr) noexcept {
        if (handle && handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
        handle = h;
    }

    [[nodiscard]] bool valid() const noexcept {
        return handle != nullptr && handle != INVALID_HANDLE_VALUE;
    }
};

class ProcessReader {
public:
    bool Attach(const wchar_t* processName);
    void Detach() noexcept;

    [[nodiscard]] bool IsAlive() const noexcept;
    [[nodiscard]] DWORD Pid() const noexcept { return pid_; }
    [[nodiscard]] std::uint32_t AirBase() const noexcept { return airBase_; }
    [[nodiscard]] std::uint32_t AirSize() const noexcept { return airSize_; }
    [[nodiscard]] bool AirBuildMatches() const noexcept { return airBuildMatches_; }
    [[nodiscard]] HWND FindMainWindow() const noexcept;

    [[nodiscard]] bool ReadBytes(std::uint32_t addr, void* out, std::size_t size) const noexcept;
    [[nodiscard]] bool WriteBytes(std::uint32_t addr, const void* data, std::size_t size) const noexcept;
    [[nodiscard]] bool CanWrite() const noexcept { return canWrite_; }

    template <typename T>
    [[nodiscard]] bool Read(std::uint32_t addr, T& out) const noexcept {
        return ReadBytes(addr, &out, sizeof(T));
    }

    template <typename T>
    [[nodiscard]] bool Write(std::uint32_t addr, const T& value) const noexcept {
        return WriteBytes(addr, &value, sizeof(T));
    }

    // Scans MEM_PRIVATE readable pages for a 32-bit aligned value.
    [[nodiscard]] std::vector<std::uint32_t> ScanPrivateU32(std::uint32_t needle, std::size_t maxResults = 16) const;

private:
    DWORD pid_ = 0;
    UniqueHandle proc_;
    std::uint32_t airBase_ = 0;
    std::uint32_t airSize_ = 0;
    bool airBuildMatches_ = false;
    bool canWrite_ = false;
};

} // namespace sanalika
