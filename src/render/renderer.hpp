#pragma once
#include "common.hpp"
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
struct ImGuiContext;
struct ImFont;

namespace leon {
class Renderer {
  public:
    HWND window = nullptr;
    float scale = 1.f;
    bool closing = false;
    bool Create(HINSTANCE module, HWND owner, int width, int height, const wchar_t* title,
                bool menu, bool watermark = false, bool borderless = false);
    void FrameBegin();
    bool FrameEnd(const wchar_t* screenshot = nullptr);
    void Destroy();
    void Resize(UINT width, UINT height);
    bool SetCaptureExcluded(bool enabled);
    void SetOpacity(float opacity);
    void SetInteractive(bool enabled);
    void Place(int x, int y, bool visible, int width, int height);
    void SetScale(float value);
    void Raise();
    bool presented = false;
    static LRESULT CALLBACK WindowProc(HWND, UINT, WPARAM, LPARAM);

  private:
    HINSTANCE module_ = nullptr;
    bool imgui_ = false;
    bool menu_ = false;
    bool watermark_ = false;
    bool borderless_ = false;
    ImGuiContext* imguiContext_ = nullptr;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGISwapChain* swap_ = nullptr;
    ID3D11RenderTargetView* view_ = nullptr;
    IDCompositionDevice* composition_ = nullptr;
    IDCompositionTarget* compositionTarget_ = nullptr;
    IDCompositionVisual* compositionVisual_ = nullptr;
    IDCompositionEffectGroup* compositionEffect_ = nullptr;
    UINT pendingWidth_ = 0;
    UINT pendingHeight_ = 0;
    RECT placement_{};
    bool shown_ = false;
    bool hasPresented_ = false;
    int opacity_ = -1;
    bool CreateView();
    bool SavePng(const wchar_t* filename);
    void UpdatePointer();
};
}
