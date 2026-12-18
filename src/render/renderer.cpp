#include "renderer.hpp"
#include "backends/imgui_impl_dx11.h"
#include "backends/imgui_impl_win32.h"
#include "imgui.h"
#include "resources.hpp"
#include "misc/freetype/imgui_freetype.h"
#include <algorithm>
#include <wincodec.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
namespace leon {
template <class T> static void Release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}
class ContextScope {
  public:
    explicit ContextScope(ImGuiContext* current) : previous_(ImGui::GetCurrentContext()) {
        ImGui::SetCurrentContext(current);
    }
    ~ContextScope() {
        ImGui::SetCurrentContext(previous_);
    }

  private:
    ImGuiContext* previous_;
};
LRESULT CALLBACK Renderer::WindowProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<Renderer*>(GetWindowLongPtrW(w, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<Renderer*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(w, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if (self && self->imgui_ && !self->menu_) {
        ContextScope context(self->imguiContext_);
        ImGui_ImplWin32_WndProcHandler(w, msg, wp, lp);
    }
    if (self && self->imgui_ && self->menu_ && !self->watermark_) {
        ContextScope context(self->imguiContext_);
        int button = -1;
        switch (msg) {
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
            button = 0;
            break;
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            button = 1;
            break;
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
            button = 2;
            break;
        }
        if (button >= 0) {
            auto& io = ImGui::GetIO();
            io.AddMousePosEvent(float(short(LOWORD(lp))), float(short(HIWORD(lp))));
            io.AddMouseButtonEvent(button, msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
                                               msg == WM_MBUTTONDOWN);
        }
    }
    if (!self)
        return DefWindowProcW(w, msg, wp, lp);
    switch (msg) {
    case WM_MOUSEACTIVATE:
        if (self->menu_)
            return MA_NOACTIVATE;
        break;
    case WM_NCHITTEST:
        if (self->watermark_)
            return HTTRANSPARENT;
        if (self->borderless_) {
            POINT position{short(LOWORD(lp)), short(HIWORD(lp))};
            ScreenToClient(w, &position);
            if (position.y < 23 && position.x < 460)
                return HTCAPTION;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            self->pendingWidth_ = LOWORD(lp);
            self->pendingHeight_ = HIWORD(lp);
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU)
            return 0;
        break;
    case WM_CLOSE:
        self->closing = true;
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
bool Renderer::CreateView() {
    ID3D11Texture2D* buffer = nullptr;
    HRESULT hr = swap_->GetBuffer(0, IID_PPV_ARGS(&buffer));
    if (SUCCEEDED(hr)) {
        hr = device_->CreateRenderTargetView(buffer, nullptr, &view_);
        buffer->Release();
    }
    return SUCCEEDED(hr);
}
bool Renderer::Create(HINSTANCE module, HWND owner, int width, int height, const wchar_t* title,
                      bool menu, bool watermark, bool borderless) {
    module_ = module;
    menu_ = menu;
    watermark_ = watermark;
    borderless_ = borderless;
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = module;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = watermark ? kWatermarkClass : (menu ? kMenuClass : L"LeonWare.Launcher.v1");
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;
    DWORD ex = WS_EX_TOOLWINDOW | (menu ? (WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP) : 0) |
               (watermark ? WS_EX_TRANSPARENT : 0);
    DWORD style =
        menu || borderless ? WS_POPUP : (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX);
    RECT rect{0, 0, width, height};
    AdjustWindowRectEx(&rect, style, FALSE, ex);
    window = CreateWindowExW(ex, wc.lpszClassName, title, style, CW_USEDEFAULT, CW_USEDEFAULT,
                             rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr,
                             module, this);
    if (!window)
        return false;
    if (!menu && borderless) {
        POINT pointer{};
        GetCursorPos(&pointer);
        MONITORINFO monitor{sizeof(monitor)};
        if (GetMonitorInfoW(MonitorFromPoint(pointer, MONITOR_DEFAULTTONEAREST), &monitor)) {
            RECT bounds{};
            GetWindowRect(window, &bounds);
            int x = monitor.rcWork.left +
                    (monitor.rcWork.right - monitor.rcWork.left - bounds.right + bounds.left) / 2;
            int y = monitor.rcWork.top +
                    (monitor.rcWork.bottom - monitor.rcWork.top - bounds.bottom + bounds.top) / 2;
            SetWindowPos(window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    scale = GetDpiForWindow(owner ? owner : window) / 96.f;
    if (menu) {
        int w = static_cast<int>(width * scale), h = static_cast<int>(height * scale);
        SetWindowPos(window, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        SetWindowRgn(window,
                     CreateRoundRectRgn(0, 0, w + 1, h + 1, int(30 * scale), int(30 * scale)),
                     FALSE);
    }
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount = 2;
    desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow = window;
    desc.SampleDesc.Count = 1;
    desc.Windowed = TRUE;
    desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    D3D_FEATURE_LEVEL level;
    HRESULT hr;
    if (menu) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                               D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                               &device_, &level, &context_);
        if (FAILED(hr))
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                                   D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                                   &device_, &level, &context_);
        IDXGIDevice* dxgiDevice = nullptr;
        IDXGIAdapter* adapter = nullptr;
        IDXGIFactory2* factory = nullptr;
        IDXGISwapChain1* chain = nullptr;
        if (SUCCEEDED(hr))
            hr = device_->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
        if (SUCCEEDED(hr))
            hr = dxgiDevice->GetAdapter(&adapter);
        if (SUCCEEDED(hr))
            hr = adapter->GetParent(IID_PPV_ARGS(&factory));
        RECT client{};
        GetClientRect(window, &client);
        DXGI_SWAP_CHAIN_DESC1 compositionDesc{};
        compositionDesc.Width = client.right;
        compositionDesc.Height = client.bottom;
        compositionDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        compositionDesc.SampleDesc.Count = 1;
        compositionDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        compositionDesc.BufferCount = 2;
        compositionDesc.Scaling = DXGI_SCALING_STRETCH;
        compositionDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        compositionDesc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        if (SUCCEEDED(hr))
            hr = factory->CreateSwapChainForComposition(device_, &compositionDesc, nullptr, &chain);
        swap_ = chain;
        if (SUCCEEDED(hr))
            hr = DCompositionCreateDevice(dxgiDevice, IID_PPV_ARGS(&composition_));
        if (SUCCEEDED(hr))
            hr = composition_->CreateTargetForHwnd(window, TRUE, &compositionTarget_);
        if (SUCCEEDED(hr))
            hr = composition_->CreateVisual(&compositionVisual_);
        if (SUCCEEDED(hr))
            hr = composition_->CreateEffectGroup(&compositionEffect_);
        if (SUCCEEDED(hr))
            hr = compositionVisual_->SetEffect(compositionEffect_);
        if (SUCCEEDED(hr))
            hr = compositionVisual_->SetContent(swap_);
        if (SUCCEEDED(hr))
            hr = compositionTarget_->SetRoot(compositionVisual_);
        if (SUCCEEDED(hr))
            hr = composition_->Commit();
        Release(factory);
        Release(adapter);
        Release(dxgiDevice);
    } else {
        hr = D3D11CreateDeviceAndSwapChain(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr,
            0, D3D11_SDK_VERSION, &desc, &swap_, &device_, &level, &context_);
        if (FAILED(hr))
            hr = D3D11CreateDeviceAndSwapChain(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr,
                0, D3D11_SDK_VERSION, &desc, &swap_, &device_, &level, &context_);
    }
    if (FAILED(hr) || !CreateView())
        return false;
    if (menu)
        SetOpacity(0.f);
    IMGUI_CHECKVERSION();
    imguiContext_ = ImGui::CreateContext();
    ImGui::SetCurrentContext(imguiContext_);
    auto& io = ImGui::GetIO();
    if (menu) {
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigNavCursorVisibleAuto = false;
        io.ConfigNavCursorVisibleAlways = false;
    }
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    if (menu) {
        io.Fonts->SetFontLoader(ImGuiFreeType::GetFontLoader());
        io.Fonts->FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    }
    auto font = ResourceBytes(module, menu ? kMenuFontResource : kLoaderFontResource);
    if (font.empty())
        return false;
    ImFontConfig fontConfig;
    fontConfig.FontDataOwnedByAtlas = false;
    fontConfig.OversampleH = menu ? 2 : 1;
    fontConfig.OversampleV = menu ? 2 : 1;
    fontConfig.PixelSnapH = !menu;
    io.FontDefault = io.Fonts->AddFontFromMemoryTTF(
        const_cast<unsigned char*>(font.data()), int(font.size()), menu ? 15.f : 10.f, &fontConfig);
    if (menu) {
        auto icons = ResourceBytes(module, kIconFontResource);
        strcpy_s(fontConfig.Name, "Cupertino");
        io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(icons.data()), int(icons.size()),
                                       17.f, &fontConfig);
    }
    if (!menu) {
        auto fallback = ResourceBytes(module, kMenuFontResource);
        ImFontConfig merge = fontConfig;
        merge.MergeMode = true;
        io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(fallback.data()),
                                       int(fallback.size()), 10.f, &merge);
    }
    ImGui::StyleColorsDark();
    auto& st = ImGui::GetStyle();
    st.FontScaleDpi = menu ? scale : 1.f;
    st.FontSizeBase = menu ? 15.f : 10.f;
    st.WindowRounding = 0;
    st.AntiAliasedFill = true;
    st.AntiAliasedLines = true;
    st.Colors[ImGuiCol_Text] = {.94f, .94f, .94f, 1};
    bool win32 = ImGui_ImplWin32_Init(window);
    bool dx11 = win32 && ImGui_ImplDX11_Init(device_, context_);
    if (!dx11) {
        if (win32)
            ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(imguiContext_);
        imguiContext_ = nullptr;
        return false;
    }
    imgui_ = true;
    return true;
}
void Renderer::Resize(UINT width, UINT height) {
    if (!width || !height || !swap_)
        return;
    ID3D11Texture2D* buffer = nullptr;
    if (SUCCEEDED(swap_->GetBuffer(0, IID_PPV_ARGS(&buffer)))) {
        D3D11_TEXTURE2D_DESC description{};
        buffer->GetDesc(&description);
        Release(buffer);
        if (description.Width == width && description.Height == height && view_)
            return;
    }
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    Release(view_);
    HRESULT result = swap_->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (SUCCEEDED(result))
        hasPresented_ = false;
    if (!CreateView())
        closing = true;
    if (FAILED(result))
        Log(L"Could not resize the GUI buffer: " + ErrorText(DWORD(result)));
}
void Renderer::FrameBegin() {
    ImGui::SetCurrentContext(imguiContext_);
    if (pendingWidth_ && pendingHeight_) {
        Resize(pendingWidth_, pendingHeight_);
        pendingWidth_ = pendingHeight_ = 0;
    }
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    if (menu_ && !watermark_)
        UpdatePointer();
    ImGui::NewFrame();
}
void Renderer::UpdatePointer() {
    auto& io = ImGui::GetIO();
    POINT position{};
    GetCursorPos(&position);
    ScreenToClient(window, &position);
    io.AddMousePosEvent(float(position.x), float(position.y));
    constexpr int buttons[]{VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
    for (int index = 0; index < 5; ++index)
        if (io.MouseDown[index] && (GetAsyncKeyState(buttons[index]) & 0x8000) == 0)
            io.AddMouseButtonEvent(index, false);
}
bool Renderer::FrameEnd(const wchar_t* screenshot) {
    ImGui::SetCurrentContext(imguiContext_);
    ImGui::Render();
    if (!view_)
        return false;
    const float clear[] = {16.f / 255, 16.f / 255, 16.f / 255, 1.f};
    const float transparent[] = {0.f, 0.f, 0.f, 0.f};
    context_->OMSetRenderTargets(1, &view_, nullptr);
    context_->ClearRenderTargetView(view_, composition_ ? transparent : clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    bool saved = !screenshot || SavePng(screenshot);
    HRESULT hr =
        swap_->Present(menu_ ? 0 : 1, menu_ && hasPresented_ ? DXGI_PRESENT_DO_NOT_WAIT : 0);
    presented = SUCCEEDED(hr) && hr != DXGI_STATUS_OCCLUDED;
    if (presented)
        hasPresented_ = true;
    if (hr == DXGI_ERROR_WAS_STILL_DRAWING)
        context_->Flush();
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
        closing = true;
    return saved && (SUCCEEDED(hr) || hr == DXGI_ERROR_WAS_STILL_DRAWING);
}
bool Renderer::SetCaptureExcluded(bool enabled) {
    DWORD desired = enabled ? 0x11 : WDA_NONE, actual = 0;
    return SetWindowDisplayAffinity(window, desired) && GetWindowDisplayAffinity(window, &actual) &&
           actual == desired;
}
void Renderer::SetOpacity(float opacity) {
    int alpha = int(std::clamp(opacity, 0.f, 1.f) * 255);
    if (alpha == opacity_)
        return;
    if (compositionVisual_) {
        if (SUCCEEDED(compositionEffect_->SetOpacity(alpha / 255.f)) &&
            SUCCEEDED(composition_->Commit()))
            opacity_ = alpha;
        return;
    }
    DWORD flags = LWA_ALPHA | (watermark_ ? LWA_COLORKEY : 0);
    if (SetLayeredWindowAttributes(window, RGB(16, 16, 16), static_cast<BYTE>(alpha), flags))
        opacity_ = alpha;
}
void Renderer::Place(int x, int y, bool visible, int width, int height) {
    RECT desired{x, y, x + width, y + height};
    if (!EqualRect(&desired, &placement_)) {
        bool resized = width != placement_.right - placement_.left ||
                       height != placement_.bottom - placement_.top;
        if (SetWindowPos(window, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE)) {
            placement_ = desired;
            if (resized)
                SetWindowRgn(window,
                             CreateRoundRectRgn(0, 0, width + 1, height + 1, int(30 * scale),
                                                int(30 * scale)),
                             FALSE);
        }
    }
    if (visible != shown_ || visible != (IsWindowVisible(window) != FALSE)) {
        ShowWindow(window, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
        if (visible)
            Raise();
        shown_ = visible;
    }
}
void Renderer::Raise() {
    SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
void Renderer::SetScale(float value) {
    if (scale == value)
        return;
    scale = value;
    ContextScope context(imguiContext_);
    ImGui::GetStyle().FontScaleDpi = scale;
}
void Renderer::SetInteractive(bool enabled) {
    LONG_PTR style = GetWindowLongPtrW(window, GWL_EXSTYLE);
    LONG_PTR desired = enabled ? (style & ~WS_EX_TRANSPARENT) : (style | WS_EX_TRANSPARENT);
    if (style != desired)
        SetWindowLongPtrW(window, GWL_EXSTYLE, desired);
}
bool Renderer::SavePng(const wchar_t* filename) {
    ID3D11Texture2D *back = nullptr, *stage = nullptr;
    if (FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&back))))
        return false;
    D3D11_TEXTURE2D_DESC desc{};
    back->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    HRESULT hr = device_->CreateTexture2D(&desc, nullptr, &stage);
    if (SUCCEEDED(hr))
        context_->CopyResource(stage, back);
    Release(back);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(hr))
        hr = context_->Map(stage, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        Release(stage);
        return false;
    }
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                          IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr))
        hr = factory->CreateStream(&stream);
    if (SUCCEEDED(hr))
        hr = stream->InitializeFromFilename(filename, GENERIC_WRITE);
    if (SUCCEEDED(hr))
        hr = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    if (SUCCEEDED(hr))
        hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr))
        hr = encoder->CreateNewFrame(&frame, nullptr);
    if (SUCCEEDED(hr))
        hr = frame->Initialize(nullptr);
    if (SUCCEEDED(hr))
        hr = frame->SetSize(desc.Width, desc.Height);
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    if (SUCCEEDED(hr))
        hr = frame->SetPixelFormat(&format);
    if (SUCCEEDED(hr) && format != GUID_WICPixelFormat32bppBGRA)
        hr = E_FAIL;
    if (SUCCEEDED(hr))
        hr = frame->WritePixels(desc.Height, mapped.RowPitch, mapped.RowPitch * desc.Height,
                                static_cast<BYTE*>(mapped.pData));
    if (SUCCEEDED(hr))
        hr = frame->Commit();
    if (SUCCEEDED(hr))
        hr = encoder->Commit();
    Release(frame);
    Release(encoder);
    Release(stream);
    Release(factory);
    context_->Unmap(stage, 0);
    Release(stage);
    return SUCCEEDED(hr);
}
void Renderer::Destroy() {
    if (imgui_) {
        ImGui::SetCurrentContext(imguiContext_);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(imguiContext_);
        imguiContext_ = nullptr;
        imgui_ = false;
    }
    if (context_) {
        context_->ClearState();
        context_->Flush();
    }
    if (compositionVisual_)
        compositionVisual_->SetContent(nullptr);
    if (compositionTarget_)
        compositionTarget_->SetRoot(nullptr);
    if (composition_)
        composition_->Commit();
    Release(compositionVisual_);
    Release(compositionEffect_);
    Release(compositionTarget_);
    Release(composition_);
    Release(view_);
    Release(swap_);
    Release(context_);
    Release(device_);
    if (window) {
        SetWindowDisplayAffinity(window, WDA_NONE);
        DestroyWindow(window);
        window = nullptr;
    }
    if (module_)
        UnregisterClassW(watermark_ ? kWatermarkClass : (menu_ ? kMenuClass : L"Leon.Launcher.v1"),
                         module_);
}
}
