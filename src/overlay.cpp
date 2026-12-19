#include "overlay.hpp"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"

#include <algorithm>
#include <cstdio>
#include <dwmapi.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace sanalika {

namespace {

constexpr wchar_t kOverlayClassName[] = L"SanalikaEspXpOverlay";

} // namespace

OverlayWindow::~OverlayWindow() {
    Destroy();
}

LRESULT CALLBACK OverlayWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) {
        return TRUE;
    }
    if (msg == WM_NCHITTEST) {
        const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if ((ex & WS_EX_TRANSPARENT) != 0) {
            return HTTRANSPARENT;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool OverlayWindow::Create() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &OverlayWindow::WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kOverlayClassName;

    classAtom_ = RegisterClassExW(&wc);
    if (classAtom_ == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW,
        kOverlayClassName,
        L"SanalikaESP",
        WS_POPUP,
        0, 0, width_, height_,
        nullptr, nullptr, wc.hInstance, nullptr);

    if (!hwnd_) {
        return false;
    }

    SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA);
    const MARGINS margins{-1, -1, -1, -1};
    DwmExtendFrameIntoClientArea(hwnd_, &margins);

    if (!CreateDeviceD3D()) {
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    static const ImWchar kGlyphRanges[] = {
        0x0020, 0x00FF, // Basic Latin + Latin Supplement
        0x0100, 0x024F, // Latin Extended-A/B (Turkish ğüşiöç, Ł, etc.)
        0x0370, 0x03FF, // Greek
        0x0400, 0x04FF, // Cyrillic
        0x2000, 0x206F, // General Punctuation
        0,
    };
    if (GetFileAttributesW(L"C:\\Windows\\Fonts\\tahoma.ttf") != INVALID_FILE_ATTRIBUTES) {
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 13.0f, nullptr, kGlyphRanges);
    } else {
        io.Fonts->AddFontDefault();
    }

    ApplyWindowsXpStyle();

    ImGui_ImplWin32_Init(hwnd_);
    ImGui_ImplDX11_Init(device_.Get(), context_.Get());
    imguiInit_ = true;

    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    return true;
}

void OverlayWindow::Destroy() noexcept {
    if (imguiInit_) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        imguiInit_ = false;
    }
    CleanupDeviceD3D();
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (classAtom_ != 0) {
        UnregisterClassW(kOverlayClassName, GetModuleHandleW(nullptr));
        classAtom_ = 0;
    }
}

bool OverlayWindow::CreateDeviceD3D() {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = static_cast<UINT>(width_);
    sd.BufferDesc.Height = static_cast<UINT>(height_);
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd_;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    const D3D_FEATURE_LEVEL featureLevels[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL createdLevel{};
    const HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        featureLevels,
        2,
        D3D11_SDK_VERSION,
        &sd,
        swapChain_.GetAddressOf(),
        device_.GetAddressOf(),
        &createdLevel,
        context_.GetAddressOf());

    if (FAILED(hr)) {
        return false;
    }

    CreateRenderTarget();
    return rtv_ != nullptr;
}

void OverlayWindow::CleanupDeviceD3D() noexcept {
    CleanupRenderTarget();
    swapChain_.Reset();
    context_.Reset();
    device_.Reset();
}

void OverlayWindow::CreateRenderTarget() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    if (SUCCEEDED(swapChain_->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf())))) {
        device_->CreateRenderTargetView(backBuffer.Get(), nullptr, rtv_.GetAddressOf());
    }
}

void OverlayWindow::CleanupRenderTarget() noexcept {
    rtv_.Reset();
}

void OverlayWindow::ApplyWindowsXpStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.ChildRounding = 2.0f;
    style.FrameRounding = 2.0f;
    style.GrabRounding = 2.0f;
    style.PopupRounding = 2.0f;
    style.ScrollbarRounding = 2.0f;
    style.TabRounding = 2.0f;
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 1.0f;
    style.ChildBorderSize = 1.0f;
    style.WindowPadding = ImVec2(8.0f, 8.0f);
    style.FramePadding = ImVec2(6.0f, 3.0f);
    style.ItemSpacing = ImVec2(8.0f, 5.0f);
    style.WindowTitleAlign = ImVec2(0.02f, 0.5f);

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.00f, 0.00f, 0.00f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.45f, 0.45f, 0.45f, 1.00f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.925f, 0.914f, 0.847f, 0.98f); // #ECE9D8 Luna Beige
    c[ImGuiCol_ChildBg]              = ImVec4(0.961f, 0.957f, 0.929f, 1.00f); // #F5F4ED
    c[ImGuiCol_PopupBg]              = ImVec4(1.000f, 1.000f, 1.000f, 0.98f);
    c[ImGuiCol_Border]               = ImVec4(0.498f, 0.616f, 0.725f, 1.00f); // #7F9DB9 XP Border
    c[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_FrameBg]              = ImVec4(1.000f, 1.000f, 1.000f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.93f, 0.96f, 1.00f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.84f, 0.90f, 0.99f, 1.00f);
    c[ImGuiCol_TitleBg]              = ImVec4(0.65f, 0.75f, 0.92f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.48f, 0.68f, 0.96f, 1.00f); // XP Luna light-blue title
    c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.65f, 0.75f, 0.92f, 0.90f);
    c[ImGuiCol_CheckMark]            = ImVec4(0.13f, 0.63f, 0.13f, 1.00f); // #21A121 XP Green
    c[ImGuiCol_SliderGrab]           = ImVec4(0.19f, 0.42f, 0.77f, 1.00f); // #316AC5
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.00f, 0.33f, 0.89f, 1.00f);
    c[ImGuiCol_Button]               = ImVec4(0.92f, 0.91f, 0.85f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.85f, 0.91f, 0.99f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.75f, 0.84f, 0.96f, 1.00f);
    c[ImGuiCol_Header]               = ImVec4(0.19f, 0.42f, 0.77f, 0.25f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.19f, 0.42f, 0.77f, 0.45f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.19f, 0.42f, 0.77f, 0.70f);
    c[ImGuiCol_Separator]            = ImVec4(0.67f, 0.66f, 0.60f, 1.00f);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.92f, 0.91f, 0.85f, 1.00f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.65f, 0.75f, 0.90f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.45f, 0.62f, 0.88f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.19f, 0.42f, 0.77f, 1.00f);
}

bool OverlayWindow::SyncToTarget(HWND targetHwnd, bool menuOpen) {
    if (!hwnd_ || !targetHwnd || !IsWindow(targetHwnd)) {
        return false;
    }
    if (IsIconic(targetHwnd)) {
        ShowWindow(hwnd_, SW_HIDE);
        return true;
    }

    const bool wantClickThrough = !menuOpen;
    if (wantClickThrough != clickThrough_) {
        LONG_PTR ex = GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
        if (wantClickThrough) {
            ex |= (WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
        } else {
            ex &= ~(WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
        }
        SetWindowLongPtrW(hwnd_, GWL_EXSTYLE, ex);
        clickThrough_ = wantClickThrough;
    }

    RECT rc{};
    if (!GetClientRect(targetHwnd, &rc)) {
        return false;
    }
    POINT tl{rc.left, rc.top};
    ClientToScreen(targetHwnd, &tl);

    const int newW = std::max(1L, rc.right - rc.left);
    const int newH = std::max(1L, rc.bottom - rc.top);

    SetWindowPos(hwnd_, HWND_TOPMOST, tl.x, tl.y, newW, newH, SWP_NOACTIVATE | SWP_SHOWWINDOW);

    if (newW != width_ || newH != height_) {
        width_ = newW;
        height_ = newH;
        if (swapChain_) {
            CleanupRenderTarget();
            swapChain_->ResizeBuffers(0, static_cast<UINT>(width_), static_cast<UINT>(height_), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
    }
    return true;
}

void OverlayWindow::Render(const EspSnapshot& snap, EspSettings& settings, bool targetFocused, bool canWrite, bool& wantsExit) {
    if (!hwnd_ || !imguiInit_ || !rtv_) {
        return;
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    ImDrawList* bg = ImGui::GetBackgroundDrawList();

    if (targetFocused && settings.espEnabled && snap.stageValid) {
        const ImVec2 origin(static_cast<float>(width_) * 0.5f, static_cast<float>(height_));
        for (const auto& ent : snap.entities) {
            if (ent.screenX < -100.0f || ent.screenX > static_cast<float>(width_) + 100.0f ||
                ent.screenY < -100.0f || ent.screenY > static_cast<float>(height_) + 100.0f) {
                continue;
            }

            const float sx = std::clamp(std::abs(ent.scaleX), 0.4f, 2.0f);
            const float sy = std::clamp(std::abs(ent.scaleY), 0.4f, 2.0f);
            const float boxW = 36.0f * sx;
            const float boxH = 88.0f * sy;

            const ImVec2 pMin(ent.screenX - boxW * 0.5f, ent.screenY - boxH);
            const ImVec2 pMax(ent.screenX + boxW * 0.5f, ent.screenY);

            const ImU32 col = ent.isLocal
                ? IM_COL32(0, 210, 255, 255)
                : (ent.hasNameplate ? IM_COL32(38, 255, 115, 240) : IM_COL32(255, 184, 38, 230));

            if (settings.showBoxes) {
                bg->AddRect(pMin, pMax, col, 0.0f, 0, 1.5f);
                bg->AddCircleFilled(ImVec2(ent.screenX, ent.screenY), 2.5f, col);
            }
            if (settings.snaplines && !ent.isLocal) {
                bg->AddLine(origin, ImVec2(ent.screenX, ent.screenY), col, 1.0f);
            }
            if (settings.showNames && !ent.utf8Name.empty()) {
                const ImVec2 ts = ImGui::CalcTextSize(ent.utf8Name.c_str());
                const ImVec2 tp(ent.screenX - ts.x * 0.5f, pMin.y - ts.y - 3.0f);
                bg->AddRectFilled(
                    ImVec2(tp.x - 3.0f, tp.y - 1.0f),
                    ImVec2(tp.x + ts.x + 3.0f, tp.y + ts.y + 1.0f),
                    IM_COL32(0, 0, 0, 160),
                    2.0f);
                bg->AddText(tp, IM_COL32(255, 255, 255, 255), ent.utf8Name.c_str());
            }
        }
    }

    if (targetFocused && settings.showHud) {
        char hud[160]{};
        std::snprintf(
            hud,
            sizeof(hud),
            "Sanalika XP | ESP: %s | Players: %zu | Speed: %.1fx | [INS] Menu [END] Exit",
            settings.espEnabled ? "ON" : "OFF",
            snap.entities.size(),
            settings.speedEnabled ? settings.speedMultiplier : 1.0f);
        const ImVec2 ts = ImGui::CalcTextSize(hud);
        bg->AddRectFilled(ImVec2(10.0f, 10.0f), ImVec2(22.0f + ts.x, 32.0f), IM_COL32(236, 233, 216, 235), 3.0f);
        bg->AddRect(ImVec2(10.0f, 10.0f), ImVec2(22.0f + ts.x, 32.0f), IM_COL32(0, 84, 227, 255), 3.0f);
        bg->AddText(ImVec2(16.0f, 14.0f), IM_COL32(0, 0, 0, 255), hud);
    }

    if (targetFocused && settings.menuOpen) {
        ImGui::SetNextWindowSize(ImVec2(340.0f, 330.0f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowPos(ImVec2(20.0f, 45.0f), ImGuiCond_FirstUseEver);

        if (ImGui::Begin("Sanalika Utility - Windows XP", &settings.menuOpen, ImGuiWindowFlags_NoCollapse)) {
            if (ImGui::BeginChild("ESPPanel", ImVec2(0.0f, 118.0f), true)) {
                ImGui::Text("ESP Ayarlari (%zu oyuncu)", snap.entities.size());
                ImGui::Separator();
                ImGui::Checkbox("ESP Aktif [F7]", &settings.espEnabled);
                ImGui::Checkbox("Kutular (Boxes)", &settings.showBoxes);
                ImGui::SameLine();
                ImGui::Checkbox("Isimler", &settings.showNames);
                ImGui::Checkbox("Cizgiler (Snaplines) [F8]", &settings.snaplines);
                ImGui::SameLine();
                ImGui::Checkbox("HUD", &settings.showHud);
            }
            ImGui::EndChild();

            if (ImGui::BeginChild("SpeedPanel", ImVec2(0.0f, 130.0f), true)) {
                std::string localName = "Araniyor...";
                for (const auto& ent : snap.entities) {
                    if (ent.isLocal && !ent.utf8Name.empty()) {
                        localName = ent.utf8Name;
                        break;
                    }
                }
                ImGui::Text("Speed (LocalPlayer: %s)", localName.c_str());
                ImGui::Separator();
                if (!canWrite) {
                    ImGui::TextColored(ImVec4(0.8f, 0.1f, 0.1f, 1.0f), "Yazma izni yok (PROCESS_VM_WRITE)");
                }
                ImGui::Checkbox("Speed Aktif", &settings.speedEnabled);
                ImGui::SliderFloat("Hiz Carpani", &settings.speedMultiplier, 1.0f, 5.0f, "%.1fx");
                ImGui::TextDisabled("Hedef: %s (+0x1C8)", localName.c_str());
            }
            ImGui::EndChild();

            if (ImGui::Button("Kapat [INS]", ImVec2(150.0f, 24.0f))) {
                settings.menuOpen = false;
            }
            ImGui::SameLine();
            if (ImGui::Button("Cikis [END]", ImVec2(150.0f, 24.0f))) {
                wantsExit = true;
            }
        }
        ImGui::End();
    }

    ImGui::Render();
    const float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    context_->OMSetRenderTargets(1, rtv_.GetAddressOf(), nullptr);
    context_->ClearRenderTargetView(rtv_.Get(), clearColor);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    swapChain_->Present(1, 0);
}

} // namespace sanalika
