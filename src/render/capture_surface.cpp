#include "capture_surface.hpp"
#include <algorithm>

namespace leon {
namespace {
constexpr wchar_t SurfaceClass[] = L"LeonWare.CaptureSurface.v1";
constexpr GLenum Framebuffer = 0x8D40;
constexpr GLenum ColorAttachment = 0x8CE0;
template <class T> T Procedure(const char* name) {
    auto address = reinterpret_cast<INT_PTR>(wglGetProcAddress(name));
    return address > 3 || address < -1 ? reinterpret_cast<T>(address) : nullptr;
}
}
LRESULT CALLBACK CaptureSurface::WindowProc(HWND window, UINT message, WPARAM word, LPARAM value) {
    if (message == WM_NCHITTEST)
        return HTTRANSPARENT;
    if (message == WM_MOUSEACTIVATE)
        return MA_NOACTIVATE;
    if (message == WM_ERASEBKGND)
        return 1;
    return DefWindowProcW(window, message, word, value);
}
bool CaptureSurface::Initialize(HMODULE module, HWND owner) {
    module_ = module;
    owner_ = owner;
    using Version = LONG(WINAPI*)(OSVERSIONINFOW*);
    auto version =
        reinterpret_cast<Version>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW system{sizeof(system)};
    if (!version || version(&system) != 0 || system.dwMajorVersion < 10 ||
        (system.dwMajorVersion == 10 && system.dwBuildNumber < 19041)) {
        error_ = ERROR_NOT_SUPPORTED;
        return false;
    }
    open_ = Procedure<OpenDevice>("wglDXOpenDeviceNV");
    close_ = Procedure<CloseDevice>("wglDXCloseDeviceNV");
    register_ = Procedure<RegisterObject>("wglDXRegisterObjectNV");
    unregister_ = Procedure<UnregisterObject>("wglDXUnregisterObjectNV");
    lock_ = Procedure<LockObjects>("wglDXLockObjectsNV");
    unlock_ = Procedure<LockObjects>("wglDXUnlockObjectsNV");
    generate_ = Procedure<GenFrames>("glGenFramebuffers");
    delete_ = Procedure<DeleteFrames>("glDeleteFramebuffers");
    bind_ = Procedure<BindFrame>("glBindFramebuffer");
    attach_ = Procedure<AttachTexture>("glFramebufferTexture2D");
    check_ = Procedure<CheckFrame>("glCheckFramebufferStatus");
    if (!open_ || !close_ || !register_ || !unregister_ || !lock_ || !unlock_ || !generate_ ||
        !delete_ || !bind_ || !attach_ || !check_) {
        error_ = ERROR_NOT_SUPPORTED;
        return false;
    }
    HRESULT result = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                       D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0,
                                       D3D11_SDK_VERSION, &device_, nullptr, &immediate_);
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
    if (SUCCEEDED(result))
        result = device_.As(&dxgi);
    if (SUCCEEDED(result))
        result = DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&composition_));
    if (SUCCEEDED(result)) {
        interop_ = open_(device_.Get());
        if (!interop_)
            result = HRESULT_FROM_WIN32(GetLastError() ? GetLastError() : ERROR_NOT_SUPPORTED);
    }
    if (FAILED(result)) {
        error_ = DWORD(result);
        Shutdown();
        return false;
    }
    WNDCLASSEXW type{sizeof(type)};
    type.hInstance = module;
    type.lpfnWndProc = WindowProc;
    type.lpszClassName = SurfaceClass;
    if (!RegisterClassExW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        error_ = GetLastError();
        Shutdown();
        return false;
    }
    window_ = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP,
        SurfaceClass, L"", WS_POPUP, 0, 0, 1, 1, owner, nullptr, module, nullptr);
    DWORD affinity = 0;
    if (!window_ || !SetWindowDisplayAffinity(window_, WDA_EXCLUDEFROMCAPTURE) ||
        !GetWindowDisplayAffinity(window_, &affinity) || affinity != WDA_EXCLUDEFROMCAPTURE) {
        error_ = GetLastError() ? GetLastError() : ERROR_NOT_SUPPORTED;
        Shutdown();
        return false;
    }
    result = composition_->CreateTargetForHwnd(window_, TRUE, &target_);
    if (SUCCEEDED(result))
        result = composition_->CreateVisual(&visual_);
    if (SUCCEEDED(result))
        result = target_->SetRoot(visual_.Get());
    if (FAILED(result)) {
        error_ = DWORD(result);
        Shutdown();
        return false;
    }
    initialized_ = true;
    protected_ = true;
    error_ = 0;
    return true;
}
void CaptureSurface::ReleaseSize() {
    if (locked_) {
        BindGame();
        unlock_(interop_, 1, &object_);
        locked_ = false;
    }
    if (object_)
        unregister_(interop_, object_);
    object_ = nullptr;
    if (framebuffer_)
        delete_(1, &framebuffer_);
    if (textureName_)
        glDeleteTextures(1, &textureName_);
    framebuffer_ = textureName_ = 0;
    texture_.Reset();
    surface_.Reset();
    width_ = height_ = 0;
}
bool CaptureSurface::Resize(int width, int height) {
    Hide();
    ReleaseSize();
    immediate_->ClearState();
    immediate_->Flush();
    HRESULT result = composition_->CreateSurface(width, height, DXGI_FORMAT_R8G8B8A8_UNORM,
                                                 DXGI_ALPHA_MODE_PREMULTIPLIED, &surface_);
    if (SUCCEEDED(result))
        result = visual_->SetContent(surface_.Get());
    D3D11_TEXTURE2D_DESC description{};
    description.Width = width;
    description.Height = height;
    description.MipLevels = description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (SUCCEEDED(result))
        result = device_->CreateTexture2D(&description, nullptr, &texture_);
    if (FAILED(result)) {
        error_ = DWORD(result);
        return false;
    }
    glGenTextures(1, &textureName_);
    object_ = register_(interop_, texture_.Get(), textureName_, GL_TEXTURE_2D, 0x0002);
    if (!object_) {
        error_ = GetLastError() ? GetLastError() : ERROR_NOT_SUPPORTED;
        return false;
    }
    generate_(1, &framebuffer_);
    D2D_MATRIX_3X2_F flip{1, 0, 0, -1, 0, float(height)};
    result = visual_->SetTransform(flip);
    if (SUCCEEDED(result))
        result = composition_->Commit();
    if (FAILED(result)) {
        error_ = DWORD(result);
        return false;
    }
    width_ = width;
    height_ = height;
    nextFrame_ = 0;
    return true;
}
bool CaptureSurface::Begin(int width, int height, bool force) {
    skipped_ = false;
    if (!initialized_ || width <= 0 || height <= 0 || IsIconic(owner_) ||
        !IsWindowVisible(owner_)) {
        Hide();
        return false;
    }
    if ((width_ != width || height_ != height) && !Resize(width, height))
        return false;
    POINT origin{};
    ClientToScreen(owner_, &origin);
    RECT placement{origin.x, origin.y, origin.x + width, origin.y + height};
    if (!EqualRect(&placement_, &placement)) {
        SetWindowPos(window_, nullptr, origin.x, origin.y, width, height,
                     SWP_NOACTIVATE | SWP_NOZORDER);
        placement_ = placement;
    }
    HMONITOR monitor = MonitorFromWindow(owner_, MONITOR_DEFAULTTONEAREST);
    if (monitor != monitor_) {
        MONITORINFOEXW info{};
        info.cbSize = sizeof(info);
        DEVMODEW mode{};
        mode.dmSize = sizeof(mode);
        int refresh = 60;
        if (GetMonitorInfoW(monitor, &info) &&
            EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode))
            refresh = std::clamp(int(mode.dmDisplayFrequency), 60, 360);
        LARGE_INTEGER frequency{};
        QueryPerformanceFrequency(&frequency);
        frameInterval_ = frequency.QuadPart / refresh;
        monitor_ = monitor;
    }
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    if (!force && shown_ && now.QuadPart < nextFrame_) {
        skipped_ = true;
        return false;
    }
    if (!force) {
        if (nextFrame_ < now.QuadPart - frameInterval_)
            nextFrame_ = now.QuadPart;
        nextFrame_ += frameInterval_;
    }
    if (!lock_(interop_, 1, &object_)) {
        error_ = GetLastError() ? GetLastError() : ERROR_GEN_FAILURE;
        Hide();
        return false;
    }
    locked_ = true;
    BindOverlay();
    attach_(Framebuffer, ColorAttachment, GL_TEXTURE_2D, textureName_, 0);
    glDrawBuffer(ColorAttachment);
    glReadBuffer(ColorAttachment);
    if (check_(Framebuffer) != 0x8CD5) {
        error_ = ERROR_INVALID_DATA;
        BindGame();
        unlock_(interop_, 1, &object_);
        locked_ = false;
        Hide();
        return false;
    }
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    error_ = 0;
    return true;
}
bool CaptureSurface::Present() {
    if (!locked_)
        return false;
    glFlush();
    BindGame();
    bool released = unlock_(interop_, 1, &object_) != FALSE;
    locked_ = false;
    if (!released) {
        error_ = GetLastError() ? GetLastError() : ERROR_GEN_FAILURE;
        Hide();
        return false;
    }
    Microsoft::WRL::ComPtr<IDXGISurface> drawing;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> destination;
    POINT offset{};
    HRESULT result = surface_->BeginDraw(nullptr, IID_PPV_ARGS(&drawing), &offset);
    if (SUCCEEDED(result)) {
        result = drawing.As(&destination);
        if (SUCCEEDED(result)) {
            D3D11_BOX region{0, 0, 0, UINT(width_), UINT(height_), 1};
            immediate_->CopySubresourceRegion(destination.Get(), 0, UINT(offset.x), UINT(offset.y),
                                              0, texture_.Get(), 0, &region);
        }
        HRESULT ended = surface_->EndDraw();
        if (SUCCEEDED(result))
            result = ended;
    }
    if (SUCCEEDED(result))
        result = composition_->Commit();
    if (FAILED(result)) {
        error_ = DWORD(result);
        Hide();
        return false;
    }
    if (!shown_) {
        ShowWindow(window_, SW_SHOWNOACTIVATE);
        shown_ = true;
    }
    return true;
}
void CaptureSurface::BindGame() {
    bind_(Framebuffer, 0);
    glDrawBuffer(GL_BACK);
    glReadBuffer(GL_BACK);
}
void CaptureSurface::BindOverlay() {
    bind_(Framebuffer, framebuffer_);
    glDrawBuffer(ColorAttachment);
    glReadBuffer(ColorAttachment);
}
void CaptureSurface::Hide() {
    if (shown_ && window_)
        ShowWindow(window_, SW_HIDE);
    shown_ = false;
}
void CaptureSurface::Shutdown() {
    Hide();
    ReleaseSize();
    if (interop_)
        close_(interop_);
    interop_ = nullptr;
    if (target_)
        target_->SetRoot(nullptr);
    if (composition_)
        composition_->Commit();
    visual_.Reset();
    target_.Reset();
    composition_.Reset();
    immediate_.Reset();
    device_.Reset();
    if (window_)
        DestroyWindow(window_);
    window_ = nullptr;
    if (module_)
        UnregisterClassW(SurfaceClass, module_);
    initialized_ = false;
}
bool CaptureSurface::Available() const {
    return initialized_;
}
DWORD CaptureSurface::Error() const {
    return error_;
}
HWND CaptureSurface::Window() const {
    return window_;
}
bool CaptureSurface::Skipped() const {
    return skipped_;
}
bool CaptureSurface::SetProtected(bool enabled) {
    if (!window_)
        return false;
    if (protected_ == enabled)
        return true;
    if (!SetWindowDisplayAffinity(window_, enabled ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE)) {
        error_ = GetLastError();
        return false;
    }
    protected_ = enabled;
    return true;
}
}
