#include "internal_renderer.hpp"
#include "resources.hpp"
#include "module_settings.hpp"
#include "widgets.hpp"
#include "misc/freetype/imgui_freetype.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_opengl3.h"
#include <algorithm>
#include <cmath>
#include <wincodec.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace leon {
template <class T> static void Release(T*& value) {
    if (value) {
        value->Release();
        value = nullptr;
    }
}
void InternalRenderer::Bind(HMODULE module, HWND window, SharedState* state) {
    module_ = module;
    window_ = window;
    state_ = state;
    thread_ = GetWindowThreadProcessId(window, nullptr);
}
bool InternalRenderer::Initialize(HDC dc) {
    if (!vulkan_)
        capture_.Initialize(state_);
    context_ = wglCreateContext(dc);
    if (!context_)
        return false;
    stopped_ = false;
    if (!wglMakeCurrent(dc, context_)) {
        wglDeleteContext(context_);
        context_ = nullptr;
        stopped_ = true;
        return false;
    }
    imgui_ = ImGui::CreateContext();
    ImGui::SetCurrentContext(imgui_);
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange | ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigNavCursorVisibleAuto = false;
    io.ConfigNavCursorVisibleAlways = false;
    io.Fonts->SetFontLoader(ImGuiFreeType::GetFontLoader());
    io.Fonts->FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LightHinting;
    auto font = ResourceBytes(module_, kMenuFontResource);
    if (font.empty())
        return false;
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    config.OversampleH = 2;
    config.OversampleV = 2;
    config.PixelSnapH = false;
    io.FontDefault = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(font.data()),
                                                    int(font.size()), 15.f, &config);
    auto nameFont = ResourceBytes(module_, kNameFontResource);
    ImFont* semibold = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(nameFont.data()),
                                                      int(nameFont.size()), 16.f, &config);
    auto icons = ResourceBytes(module_, kIconFontResource);
    strcpy_s(config.Name, "Cupertino");
    ImFont* iconFont = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(icons.data()),
                                                      int(icons.size()), 17.f, &config);
    auto bitmap = ResourceBytes(module_, kLoaderFontResource);
    config.OversampleH = config.OversampleV = 1;
    config.PixelSnapH = true;
    config.FontLoaderFlags =
        ImGuiFreeTypeLoaderFlags_MonoHinting | ImGuiFreeTypeLoaderFlags_Monochrome;
    strcpy_s(config.Name, "SmallFonts");
    ImFont* smallFont = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(bitmap.data()),
                                                       int(bitmap.size()), 10.f, &config);
    hud_.Fonts(iconFont, smallFont);
    esp_.InitializeGraphics(module_, &client_.Bridge(), semibold);
    ImGui::StyleColorsDark();
    platform_ = ImGui_ImplWin32_Init(window_);
    graphics_ = platform_ && ImGui_ImplOpenGL3_Init("#version 330 core");
    if (graphics_)
        surface_.Initialize(module_, window_);
    return graphics_;
}
bool InternalRenderer::Render(HDC dc) {
    if (GetCurrentThreadId() != thread_ ||
        (!vulkan_ && (WindowFromDC(dc) != window_ || !wglGetCurrentContext())))
        return false;
    HGLRC previous = wglGetCurrentContext();
    HDC previousDc = wglGetCurrentDC();
    dc_ = dc;
    client_.Frame(*state_);
    RECT area{};
    GetClientRect(window_, &area);
    if (area.right <= 0 || area.bottom <= 0 || IsIconic(window_)) {
        surface_.Hide();
        return false;
    }
    if (context_ && capture_.Available() && !surface_.Available()) {
        bool requested = Read(state_->capture) != 0;
        bool prepared = requested && capture_.Snapshot(area.right, area.bottom);
        Write(state_->captureApplied, requested ? (prepared ? 1 : -1) : 0);
    }
    if (!context_ && !Initialize(dc)) {
        wcscpy_s(state_->error, L"Could not initialize the internal OpenGL renderer.");
        Write(state_->ready, -1);
        Shutdown();
        wglMakeCurrent(previousDc, previous);
        return false;
    }
    if (!wglMakeCurrent(dc, context_)) {
        wcscpy_s(state_->error,
                 L"The game render context is changing. Waiting for the next frame.");
        return false;
    }
    ImGui::SetCurrentContext(imgui_);
    auto& style = ImGui::GetStyle();
    if (vulkan_ && !surface_.Available()) {
        wcscpy_s(state_->error, L"Could not initialize the Vulkan composition surface.");
        Write(state_->ready, -1);
        wglMakeCurrent(previousDc, previous);
        return false;
    }
    float dpi = GetDpiForWindow(window_) / 96.f;
    float scale = dpi * std::clamp(Read(state_->guiScale), 75L, 175L) / 100.f;
    style.FontScaleDpi = scale;
    style.FontSizeBase = 15.f;
    ImGui_ImplOpenGL3_NewFrame();
    LARGE_INTEGER blurStart{}, blurEnd{}, blurFrequency{};
    QueryPerformanceCounter(&blurStart);
    bool needsBlur =
        Read(state_->features.hud) &&
        (Read(state_->features.hudWatermark) || Read(state_->features.hudKeybinds) ||
         Read(state_->features.hudArrayList) || Read(state_->features.hudNotifications));
    unsigned blurred = blur_.Frame(window_, area.right, area.bottom, vulkan_, needsBlur);
    QueryPerformanceCounter(&blurEnd);
    QueryPerformanceFrequency(&blurFrequency);
    Write(state_->hudBlurReady, blurred ? 1 : 0);
    Write(state_->hudBlurMicros,
          LONG((blurEnd.QuadPart - blurStart.QuadPart) * 1000000 / blurFrequency.QuadPart));
    SetHudBackdrop(ImTextureID(blurred), {float(area.right), float(area.bottom)});
    ImGui_ImplWin32_NewFrame();
    auto& io = ImGui::GetIO();
    if ((io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0) && Read(state_->renderWidth) > 0 &&
        Read(state_->renderHeight) > 0)
        io.DisplaySize = {float(Read(state_->renderWidth)), float(Read(state_->renderHeight))};
    ImGui::NewFrame();
    ImVec2 frame = ImGui::GetIO().DisplaySize;
    if (frame.x <= 0 || frame.y <= 0) {
        ImGui::EndFrame();
        wglMakeCurrent(previousDc, previous);
        return false;
    }
    Write(state_->renderWidth, LONG(frame.x));
    Write(state_->renderHeight, LONG(frame.y));
    LONG screenshot = InterlockedExchange(&state_->screenshot, 0);
    std::wstring screenshotPath = screenshot ? state_->screenshotPath : L"";
    bool saved = false;
    if (screenshot == 4)
        saved = SavePng(screenshotPath.c_str(), 0, 0, int(frame.x), int(frame.y), int(frame.y));
    esp_.Draw(*state_, frame);
    client_.DrawAim(*state_, frame);
    float delta = std::min(ImGui::GetIO().DeltaTime, .1f);
    visibility_ =
        std::clamp(visibility_ + (Read(state_->visible) ? delta : -delta) / .18f, 0.f, 1.f);
    float opacity = visibility_ * visibility_ * (3.f - 2.f * visibility_);
    ImVec2 menuPosition{std::floor((frame.x - 312 * scale) * .5f),
                        std::floor((frame.y - 250 * scale) * .5f)};
    if (opacity > .001f)
        DrawMenu(*state_, menuAnimation_, scale, menuPosition, opacity,
                 surface_.Available() || capture_.Available());
    float hudScale = dpi * std::clamp(Read(state_->features.hudScale), 75L, 175L) / 100.f;
    style.FontScaleDpi = hudScale;
    hud_.Draw(*state_, watermarkAnimation_, hudScale);
    ImGui::PushFont(ImGui::GetIO().FontDefault, 14.f);
    float markWidth = WatermarkWidth(*state_, hudScale);
    ImGui::PopFont();
    style.FontScaleDpi = dpi;
    ImGui::Render();
    LARGE_INTEGER start{}, end{}, frequency{};
    QueryPerformanceCounter(&start);
    surface_.SetProtected(Read(state_->capture) != 0);
    bool separated = (vulkan_ || Read(state_->capture)) && surface_.Available();
    protectedFrame_ = separated && surface_.Begin(int(frame.x), int(frame.y), screenshot != 0);
    if (!separated) {
        surface_.Hide();
        glDrawBuffer(GL_BACK);
    }
    if (!separated || protectedFrame_)
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (screenshot && screenshot != 4) {
        saved = screenshot == 3 ? SavePng(screenshotPath.c_str(), 0, 0, int(frame.x), int(frame.y),
                                          int(frame.y))
                : screenshot == 2
                    ? SavePng(screenshotPath.c_str(), int(watermarkAnimation_.position.x),
                              int(watermarkAnimation_.position.y), int(markWidth),
                              int(32 * hudScale), int(frame.y))
                    : SavePng(screenshotPath.c_str(), int(menuPosition.x), int(menuPosition.y),
                              int(312 * scale), int(250 * scale), int(frame.y));
    }
    if (separated) {
        bool updated = protectedFrame_ && surface_.Present();
        bool presented = updated || surface_.Skipped();
        protectedFrame_ = false;
        if (!presented && surface_.Error())
            surface_.Shutdown();
        Write(state_->captureApplied, Read(state_->capture) ? (presented ? 1 : -1) : 0);
        Write(state_->captureBackend, vulkan_ ? 3 : (surface_.Available() ? 2 : 1));
        if (updated) {
            InterlockedIncrement(&state_->captureSurfaceFrames);
            InterlockedIncrement(&state_->captureFrames);
        }
    } else {
        Write(state_->captureBackend, Read(state_->capture) ? 1 : 0);
        if (!Read(state_->capture))
            Write(state_->captureApplied, 0);
    }
    Write(state_->captureError, LONG(surface_.Error()));
    if (screenshot)
        Write(state_->screenshotDone, saved ? 1 : -1);
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    Write(state_->captureMicros,
          LONG((end.QuadPart - start.QuadPart) * 1000000 / frequency.QuadPart));
    glFlush();
    InterlockedIncrement(&state_->uiFrames);
    Write(state_->ready, 1);
    state_->error[0] = 0;
    wglMakeCurrent(previousDc, previous);
    return true;
}
bool InternalRenderer::RenderVulkan() {
    if (GetCurrentThreadId() != thread_)
        return false;
    vulkan_ = true;
    if (!helper_) {
        WNDCLASSEXW type{sizeof(type)};
        type.style = CS_OWNDC;
        type.lpfnWndProc = DefWindowProcW;
        type.hInstance = module_;
        type.lpszClassName = L"LeonWare.RenderContext.v1";
        if (!RegisterClassExW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            return false;
        helper_ = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, type.lpszClassName, L"",
                                  WS_POPUP, 0, 0, 1, 1, window_, nullptr, module_, nullptr);
        helperDc_ = helper_ ? GetDC(helper_) : nullptr;
        PIXELFORMATDESCRIPTOR pixel{sizeof(pixel), 1};
        pixel.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pixel.iPixelType = PFD_TYPE_RGBA;
        pixel.cColorBits = 32;
        pixel.cAlphaBits = 8;
        int format = helperDc_ ? ChoosePixelFormat(helperDc_, &pixel) : 0;
        if (!format || !SetPixelFormat(helperDc_, format, &pixel)) {
            if (helperDc_)
                ReleaseDC(helper_, helperDc_);
            if (helper_)
                DestroyWindow(helper_);
            helper_ = nullptr;
            helperDc_ = nullptr;
            return false;
        }
    }
    return Render(helperDc_);
}
void* InternalRenderer::VulkanPresentAddress(JNIEnv* env) const {
    return const_cast<InternalRenderer*>(this)->client_.Bridge().VulkanPresent(env);
}
void InternalRenderer::HandleMessage(UINT message, WPARAM word, LPARAM value) {
    client_.MouseMessage(message, value);
    if (imgui_ && platform_ && GetCurrentThreadId() == thread_) {
        ImGui::SetCurrentContext(imgui_);
        ImGui_ImplWin32_WndProcHandler(window_, message, word, value);
    }
}
bool InternalRenderer::Shutdown() {
    client_.RestoreCooldown();
    capture_.ReleaseImages(dc_);
    if (context_) {
        HGLRC previous = wglGetCurrentContext();
        HDC previousDc = wglGetCurrentDC();
        if (!dc_ || !wglMakeCurrent(dc_, context_))
            return false;
        ImGui::SetCurrentContext(imgui_);
        SetHudBackdrop(0, {});
        blur_.Shutdown();
        surface_.Shutdown();
        esp_.ShutdownGraphics();
        if (graphics_)
            ImGui_ImplOpenGL3_Shutdown();
        if (platform_)
            ImGui_ImplWin32_Shutdown();
        if (imgui_)
            ImGui::DestroyContext(imgui_);
        imgui_ = nullptr;
        graphics_ = platform_ = false;
        glFinish();
        wglMakeCurrent(previous == context_ ? nullptr : previousDc,
                       previous == context_ ? nullptr : previous);
        wglDeleteContext(context_);
        context_ = nullptr;
    }
    if (helperDc_)
        ReleaseDC(helper_, helperDc_);
    if (helper_)
        DestroyWindow(helper_);
    helperDc_ = nullptr;
    helper_ = nullptr;
    UnregisterClassW(L"LeonWare.RenderContext.v1", module_);
    stopped_ = true;
    return true;
}
bool InternalRenderer::Stopped() const {
    return stopped_.load();
}
void InternalRenderer::RemoveCaptureHook() {
    capture_.RemoveHook();
}
void InternalRenderer::PrepareEsp(JNIEnv* env, jclass minecraft) {
    Write(state_->espReady, esp_.Prepare(env, minecraft) ? 1 : -1);
    client_.Prepare(env, minecraft, module_, *state_);
}
void InternalRenderer::ReleaseEsp(JNIEnv* env) {
    esp_.Release(env);
    client_.Release(env);
}
void InternalRenderer::ResetMouse() {
    client_.ResetMouse(*state_);
}
bool InternalRenderer::SavePng(const wchar_t* path, int x, int y, int width, int height,
                               int frameHeight) {
    if (x < 0 || y < 0 || width <= 0 || height <= 0 || y + height > frameHeight)
        return false;
    std::vector<unsigned char> pixels(size_t(width) * height * 4), flipped(pixels.size());
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(protectedFrame_ ? 0x8CE0 : GL_BACK);
    glReadPixels(x, frameHeight - y - height, width, height, 0x80E1, GL_UNSIGNED_BYTE,
                 pixels.data());
    if (protectedFrame_) {
        std::vector<unsigned char> overlay = pixels;
        surface_.BindGame();
        glReadPixels(x, frameHeight - y - height, width, height, 0x80E1, GL_UNSIGNED_BYTE,
                     pixels.data());
        for (size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
            unsigned inverse = 255 - overlay[pixel + 3];
            for (unsigned channel = 0; channel < 3; ++channel)
                pixels[pixel + channel] = static_cast<unsigned char>(
                    std::min(255u, overlay[pixel + channel] +
                                       (pixels[pixel + channel] * inverse + 127) / 255));
            pixels[pixel + 3] = 255;
        }
        surface_.BindOverlay();
    }
    size_t stride = size_t(width) * 4;
    for (int row = 0; row < height; ++row)
        memcpy(flipped.data() + row * stride, pixels.data() + (height - row - 1) * stride, stride);
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    HRESULT result = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&factory));
    if (SUCCEEDED(result))
        result = factory->CreateStream(&stream);
    if (SUCCEEDED(result))
        result = stream->InitializeFromFilename(path, GENERIC_WRITE);
    if (SUCCEEDED(result))
        result = factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    if (SUCCEEDED(result))
        result = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    if (SUCCEEDED(result))
        result = encoder->CreateNewFrame(&frame, nullptr);
    if (SUCCEEDED(result))
        result = frame->Initialize(nullptr);
    if (SUCCEEDED(result))
        result = frame->SetSize(width, height);
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    if (SUCCEEDED(result))
        result = frame->SetPixelFormat(&format);
    if (SUCCEEDED(result))
        result = frame->WritePixels(height, UINT(stride), UINT(flipped.size()), flipped.data());
    if (SUCCEEDED(result))
        result = frame->Commit();
    if (SUCCEEDED(result))
        result = encoder->Commit();
    Release(frame);
    Release(encoder);
    Release(stream);
    Release(factory);
    if (SUCCEEDED(com))
        CoUninitialize();
    return SUCCEEDED(result);
}
}
