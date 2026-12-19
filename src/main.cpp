#include "offsets.hpp"
#include "overlay.hpp"
#include "process_reader.hpp"
#include "stage_scanner.hpp"

#include <Windows.h>
#include <cstdio>

namespace {

[[nodiscard]] bool WasKeyPressed(int vk) noexcept {
    return (GetAsyncKeyState(vk) & 1) != 0;
}

void RestoreSpeedIfNeeded(const sanalika::ProcessReader& reader, sanalika::EspSettings& settings) noexcept {
    if (settings.lastSpeedTargetAs3 != 0) {
        constexpr double kDefaultSpeed = 1.0;
        (void)reader.Write(settings.lastSpeedTargetAs3 + sanalika::AirOffsets::kPlayerSpeedOffset, kDefaultSpeed);
        settings.lastSpeedTargetAs3 = 0;
    }
}

} // namespace

int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    sanalika::ProcessReader reader;
    if (!reader.Attach(L"Sanalika.exe")) {
        std::printf("[!] Sanalika.exe not found or Adobe AIR.dll not loaded.\n");
        return 1;
    }

    std::printf(
        "[+] Attached to Sanalika.exe (PID %lu), Adobe AIR.dll @ 0x%08X (size 0x%X, build: %s, write: %s)\n",
        reader.Pid(),
        reader.AirBase(),
        reader.AirSize(),
        reader.AirBuildMatches() ? "yes" : "no",
        reader.CanWrite() ? "yes" : "no");

    HWND targetHwnd = reader.FindMainWindow();
    if (!targetHwnd) {
        std::printf("[!] Could not locate Sanalika main window.\n");
        return 1;
    }

    sanalika::OverlayWindow overlay;
    if (!overlay.Create()) {
        std::printf("[!] Failed to initialize D3D11 + ImGui overlay.\n");
        return 1;
    }

    sanalika::StageScanner scanner;
    sanalika::EspSettings settings;

    std::printf("[+] Windows XP ImGui overlay active. [INSERT] Menu, [F7] ESP, [F8] Lines, [END] Exit.\n");

    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running || !reader.IsAlive()) {
            break;
        }

        if (WasKeyPressed(VK_END)) {
            break;
        }
        if (WasKeyPressed(VK_INSERT)) {
            settings.menuOpen = !settings.menuOpen;
        }
        if (WasKeyPressed(VK_F7)) {
            settings.espEnabled = !settings.espEnabled;
        }
        if (WasKeyPressed(VK_F8)) {
            settings.snaplines = !settings.snaplines;
        }

        if (!IsWindow(targetHwnd)) {
            targetHwnd = reader.FindMainWindow();
        }
        if (!targetHwnd || !overlay.SyncToTarget(targetHwnd, settings.menuOpen)) {
            Sleep(50);
            continue;
        }

        const HWND fg = GetForegroundWindow();
        const bool focused = (fg == targetHwnd || fg == overlay.Hwnd());

        sanalika::EspSnapshot snap;
        if (settings.espEnabled || settings.speedEnabled || settings.menuOpen) {
            snap = scanner.Capture(reader);
        }

        if (settings.speedEnabled && reader.CanWrite()) {
            std::uint32_t targetAs3 = 0;
            for (const auto& ent : snap.entities) {
                if (ent.isLocal) {
                    targetAs3 = ent.as3Addr;
                    break;
                }
            }
            if (targetAs3 != 0) {
                if (settings.lastSpeedTargetAs3 != 0 && settings.lastSpeedTargetAs3 != targetAs3) {
                    RestoreSpeedIfNeeded(reader, settings);
                }
                const double speedVal = static_cast<double>(settings.speedMultiplier);
                if (reader.Write(targetAs3 + sanalika::AirOffsets::kPlayerSpeedOffset, speedVal)) {
                    settings.lastSpeedTargetAs3 = targetAs3;
                }
            }
        } else {
            RestoreSpeedIfNeeded(reader, settings);
        }

        bool wantsExit = false;
        overlay.Render(snap, settings, focused, reader.CanWrite(), wantsExit);
        if (wantsExit) {
            break;
        }
        Sleep(8);
    }

    RestoreSpeedIfNeeded(reader, settings);
    overlay.Destroy();
    reader.Detach();
    std::printf("[*] Clean exit.\n");
    return 0;
}
