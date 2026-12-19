#pragma once

#include "stage_scanner.hpp"

#include <Windows.h>
#include <d3d11.h>
#include <string>
#include <wrl/client.h>

namespace sanalika {

struct EspSettings {
    bool menuOpen = true;
    bool espEnabled = true;
    bool showBoxes = true;
    bool showNames = true;
    bool snaplines = true;
    bool showHud = true;

    bool speedEnabled = false;
    float speedMultiplier = 1.0f;
    std::string targetPlayerUtf8;
    std::uint32_t lastSpeedTargetAs3 = 0;
};

class OverlayWindow {
public:
    ~OverlayWindow();

    [[nodiscard]] bool Create();
    void Destroy() noexcept;

    [[nodiscard]] bool SyncToTarget(HWND targetHwnd, bool menuOpen);
    void Render(const EspSnapshot& snap, EspSettings& settings, bool targetFocused, bool canWrite, bool& wantsExit);

    [[nodiscard]] HWND Hwnd() const noexcept { return hwnd_; }

private:
    [[nodiscard]] bool CreateDeviceD3D();
    void CleanupDeviceD3D() noexcept;
    void CreateRenderTarget();
    void CleanupRenderTarget() noexcept;
    void ApplyWindowsXpStyle();

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    HWND hwnd_ = nullptr;
    ATOM classAtom_ = 0;
    int width_ = 1000;
    int height_ = 600;
    bool clickThrough_ = false;
    bool imguiInit_ = false;

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv_;
};

} // namespace sanalika
