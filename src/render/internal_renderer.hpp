#pragma once
#include "common.hpp"
#include "menu.hpp"
#include "capture_filter.hpp"
#include "capture_surface.hpp"
#include "player_esp.hpp"
#include "client_access.hpp"
#include "hud.hpp"
#include "gpu_blur.hpp"
#include <atomic>
#include <gl/GL.h>

namespace leon {
class InternalRenderer {
  public:
    void Bind(HMODULE module, HWND window, SharedState* state);
    bool Render(HDC dc);
    bool RenderVulkan();
    void* VulkanPresentAddress(JNIEnv* env) const;
    void HandleMessage(UINT message, WPARAM word, LPARAM value);
    bool Shutdown();
    bool Stopped() const;
    void RemoveCaptureHook();
    void PrepareEsp(JNIEnv* env, jclass minecraft);
    void ReleaseEsp(JNIEnv* env);
    void ResetMouse();

  private:
    HMODULE module_ = nullptr;
    HWND window_ = nullptr;
    SharedState* state_ = nullptr;
    HGLRC context_ = nullptr;
    HDC dc_ = nullptr;
    HWND helper_ = nullptr;
    HDC helperDc_ = nullptr;
    bool vulkan_ = false;
    ImGuiContext* imgui_ = nullptr;
    bool platform_ = false;
    bool graphics_ = false;
    DWORD thread_ = 0;
    std::atomic<bool> stopped_{true};
    MenuAnimation menuAnimation_;
    WatermarkAnimation watermarkAnimation_;
    HudRenderer hud_;
    float visibility_ = 0.f;
    CaptureFilter capture_;
    CaptureSurface surface_;
    bool protectedFrame_ = false;
    PlayerEsp esp_;
    ClientAccess client_;
    GpuBlur blur_;
    bool Initialize(HDC dc);
    bool SavePng(const wchar_t* path, int x, int y, int width, int height, int frameHeight);
};
}
