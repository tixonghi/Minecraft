#include "gpu_blur.hpp"
#include "backends/imgui_impl_opengl3_loader.h"
#include <d3d11.h>
#include <dxgi1_2.h>
#include <dwmapi.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <array>
#include <algorithm>
#include <wrl/client.h>

extern "C"
    __declspec(dllimport) void APIENTRY glColorMask(GLboolean, GLboolean, GLboolean, GLboolean);
extern "C" __declspec(dllimport) void APIENTRY glReadBuffer(GLenum);
extern "C" __declspec(dllimport) void APIENTRY glDrawBuffer(GLenum);

namespace leon {
namespace {
template <class T> T Function(const char* name) {
    auto address = reinterpret_cast<INT_PTR>(wglGetProcAddress(name));
    return address > 3 || address < -1 ? reinterpret_cast<T>(address) : nullptr;
}
constexpr GLenum Framebuffer = 0x8D40, ColorAttachment = 0x8CE0;
}
struct GpuBlur::Impl {
    using Generate = void(APIENTRY*)(GLsizei, GLuint*);
    using Delete = void(APIENTRY*)(GLsizei, const GLuint*);
    using Bind = void(APIENTRY*)(GLenum, GLuint);
    using Attach = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
    using Blit = void(APIENTRY*)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield,
                                 GLenum);
    using Draw = void(APIENTRY*)(GLenum, GLint, GLsizei);
    using Uniform = void(APIENTRY*)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
    using Open = HANDLE(WINAPI*)(void*);
    using Close = BOOL(WINAPI*)(HANDLE);
    using Register = HANDLE(WINAPI*)(HANDLE, void*, GLuint, GLenum, GLenum);
    using Unregister = BOOL(WINAPI*)(HANDLE, HANDLE);
    using Lock = BOOL(WINAPI*)(HANDLE, GLint, HANDLE*);
    Generate generate = nullptr;
    Delete remove = nullptr;
    Bind bind = nullptr;
    Attach attach = nullptr;
    Blit blit = nullptr;
    Draw draw = nullptr;
    Uniform uniform = nullptr;
    Open open = nullptr;
    Close close = nullptr;
    Register registerObject = nullptr;
    Unregister unregisterObject = nullptr;
    Lock lock = nullptr, unlock = nullptr;
    GLuint program = 0, vao = 0, frame = 0;
    GLint parameters = -1;
    std::array<GLuint, 4> textures{};
    std::array<int, 4> widths{}, heights{};
    int width = 0, height = 0;
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> immediate;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> captured;
    winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool pool{nullptr};
    winrt::Windows::Graphics::Capture::GraphicsCaptureSession session{nullptr};
    winrt::Windows::Graphics::Capture::GraphicsCaptureItem item{nullptr};
    winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice winDevice{nullptr};
    HANDLE interop = nullptr, object = nullptr;
    GLuint captureTexture = 0;
    int captureWidth = 0, captureHeight = 0;
    int poolWidth = 0, poolHeight = 0;
    ULONGLONG retry = 0;
    bool valid = false;
    ULONGLONG updatedAt = 0;
    bool com = false;

    bool Initialize() {
        generate = Function<Generate>("glGenFramebuffers");
        remove = Function<Delete>("glDeleteFramebuffers");
        bind = Function<Bind>("glBindFramebuffer");
        attach = Function<Attach>("glFramebufferTexture2D");
        blit = Function<Blit>("glBlitFramebuffer");
        draw = Function<Draw>("glDrawArrays");
        uniform = Function<Uniform>("glUniform4f");
        if (!generate || !remove || !bind || !attach || !blit || !draw || !uniform)
            return false;
        const char* vertex = R"(#version 330 core
out vec2 uv;
void main(){vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);uv=p;gl_Position=vec4(p*2.0-1.0,0,1);})";
        const char* fragment = R"(#version 330 core
in vec2 uv;out vec4 color;uniform sampler2D image;uniform vec4 step;
void main(){vec2 p=vec2(uv.x,step.w>0.5?1.0-uv.y:uv.y);vec2 h=step.xy*1.25;
if(step.z<0.5){color=(texture(image,p)*4.0+texture(image,p+vec2(-h.x,-h.y))+texture(image,p+vec2(h.x,h.y))+texture(image,p+vec2(h.x,-h.y))+texture(image,p+vec2(-h.x,h.y)))/8.0;}
else{color=(texture(image,p+vec2(-h.x*2,0))+texture(image,p+vec2(-h.x,h.y))*2.0+texture(image,p+vec2(0,h.y*2))+texture(image,p+vec2(h.x,h.y))*2.0+texture(image,p+vec2(h.x*2,0))+texture(image,p+vec2(h.x,-h.y))*2.0+texture(image,p+vec2(0,-h.y*2))+texture(image,p+vec2(-h.x,-h.y))*2.0)/12.0;}color.a=1.0;})";
        auto shader = [](GLenum type, const char* source) {
            GLuint result = glCreateShader(type);
            glShaderSource(result, 1, &source, nullptr);
            glCompileShader(result);
            GLint success = 0;
            glGetShaderiv(result, GL_COMPILE_STATUS, &success);
            if (!success) {
                glDeleteShader(result);
                return GLuint(0);
            }
            return result;
        };
        GLuint vs = shader(GL_VERTEX_SHADER, vertex), fs = shader(GL_FRAGMENT_SHADER, fragment);
        if (!vs || !fs) {
            if (vs)
                glDeleteShader(vs);
            if (fs)
                glDeleteShader(fs);
            return false;
        }
        program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        glDeleteShader(vs);
        glDeleteShader(fs);
        GLint success = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success)
            return false;
        parameters = glGetUniformLocation(program, "step");
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "image"), 0);
        glUseProgram(0);
        glGenVertexArrays(1, &vao);
        generate(1, &frame);
        return true;
    }
    void Resize(int w, int h) {
        if (width == w && height == h)
            return;
        glDeleteTextures(4, textures.data());
        glGenTextures(4, textures.data());
        width = w;
        height = h;
        for (unsigned index = 0; index < 4; ++index) {
            widths[index] = std::max(1, w >> (index + 1));
            heights[index] = std::max(1, h >> (index + 1));
            glBindTexture(GL_TEXTURE_2D, textures[index]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, 0x812F);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, 0x812F);
            glTexImage2D(GL_TEXTURE_2D, 0, 0x8058, widths[index], heights[index], 0, GL_RGBA,
                         GL_UNSIGNED_BYTE, nullptr);
        }
        valid = false;
    }
    void StopCapture() {
        try {
            if (session)
                session.Close();
        } catch (...) {
        }
        try {
            if (pool)
                pool.Close();
        } catch (...) {
        }
        session = nullptr;
        pool = nullptr;
        item = nullptr;
        winDevice = nullptr;
        if (object && interop)
            unregisterObject(interop, object);
        object = nullptr;
        if (captureTexture)
            glDeleteTextures(1, &captureTexture);
        captureTexture = 0;
        captured.Reset();
        if (interop)
            close(interop);
        interop = nullptr;
        immediate.Reset();
        device.Reset();
        captureWidth = captureHeight = 0;
        poolWidth = poolHeight = 0;
    }
    bool StartCapture(HWND window) {
        if (session)
            return true;
        if (GetTickCount64() < retry)
            return false;
        retry = GetTickCount64() + 5000;
        try {
            if (!com) {
                HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                com = SUCCEEDED(result);
            }
            open = Function<Open>("wglDXOpenDeviceNV");
            close = Function<Close>("wglDXCloseDeviceNV");
            registerObject = Function<Register>("wglDXRegisterObjectNV");
            unregisterObject = Function<Unregister>("wglDXUnregisterObjectNV");
            lock = Function<Lock>("wglDXLockObjectsNV");
            unlock = Function<Lock>("wglDXUnlockObjectsNV");
            if (!open || !close || !registerObject || !unregisterObject || !lock || !unlock)
                return false;
            winrt::check_hresult(D3D11CreateDevice(
                nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &immediate));
            Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
            winrt::check_hresult(device.As(&dxgi));
            winrt::com_ptr<IInspectable> inspectable;
            winrt::check_hresult(
                CreateDirect3D11DeviceFromDXGIDevice(dxgi.Get(), inspectable.put()));
            winDevice =
                inspectable.as<winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice>();
            auto factory = winrt::get_activation_factory<
                winrt::Windows::Graphics::Capture::GraphicsCaptureItem,
                IGraphicsCaptureItemInterop>();
            winrt::check_hresult(factory->CreateForWindow(
                window, winrt::guid_of<winrt::Windows::Graphics::Capture::GraphicsCaptureItem>(),
                winrt::put_abi(item)));
            pool =
                winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool::CreateFreeThreaded(
                    winDevice,
                    winrt::Windows::Graphics::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,
                    2, item.Size());
            poolWidth = item.Size().Width;
            poolHeight = item.Size().Height;
            session = pool.CreateCaptureSession(item);
            session.IsCursorCaptureEnabled(false);
            try {
                session.IsBorderRequired(false);
            } catch (const winrt::hresult_error&) {
            }
            session.StartCapture();
            interop = open(device.Get());
            if (!interop) {
                StopCapture();
                return false;
            }
            return true;
        } catch (...) {
            StopCapture();
            return false;
        }
    }
    bool Capture(HWND window) {
        if (!StartCapture(window))
            return false;
        try {
            auto latest = pool.TryGetNextFrame();
            if (!latest)
                return false;
            auto size = latest.ContentSize();
            if (size.Width <= 0 || size.Height <= 0) {
                latest.Close();
                return false;
            }
            if (size.Width > poolWidth || size.Height > poolHeight) {
                latest.Close();
                latest = nullptr;
                StopCapture();
                retry = 0;
                return false;
            }
            auto access =
                latest.Surface()
                    .as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
            Microsoft::WRL::ComPtr<ID3D11Texture2D> source;
            winrt::check_hresult(access->GetInterface(IID_PPV_ARGS(&source)));
            D3D11_TEXTURE2D_DESC description{};
            source->GetDesc(&description);
            if (captureWidth != int(description.Width) ||
                captureHeight != int(description.Height)) {
                if (object)
                    unregisterObject(interop, object);
                object = nullptr;
                captured.Reset();
                if (!captureTexture)
                    glGenTextures(1, &captureTexture);
                description.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
                description.MiscFlags = 0;
                winrt::check_hresult(device->CreateTexture2D(&description, nullptr, &captured));
                object =
                    registerObject(interop, captured.Get(), captureTexture, GL_TEXTURE_2D, 0x0000);
                if (!object)
                    return false;
                captureWidth = int(description.Width);
                captureHeight = int(description.Height);
            }
            immediate->CopyResource(captured.Get(), source.Get());
            latest.Close();
            return true;
        } catch (...) {
            StopCapture();
            return false;
        }
    }
    void Pass(GLuint source, GLuint target, int w, int h, int sourceW, int sourceH, bool up) {
        bind(Framebuffer, frame);
        attach(Framebuffer, ColorAttachment, GL_TEXTURE_2D, target, 0);
        glViewport(0, 0, w, h);
        glBindTexture(GL_TEXTURE_2D, source);
        uniform(parameters, 1.f / sourceW, 1.f / sourceH, up ? 1.f : 0.f, 0);
        draw(GL_TRIANGLES, 0, 3);
    }
    GLuint Render(HWND window, int w, int h, bool vulkan) {
        if (!program && !Initialize())
            return 0;
        Resize(w, h);
        glActiveTexture(GL_TEXTURE0);
        glDisable(GL_BLEND);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        if (vulkan) {
            bool updated = Capture(window);
            if (!updated)
                return valid && GetTickCount64() - updatedAt < 500 ? textures[0] : 0;
            if (!object || !lock(interop, 1, &object))
                return valid ? textures[0] : 0;
            bind(0x8CA8, frame);
            attach(0x8CA8, ColorAttachment, GL_TEXTURE_2D, captureTexture, 0);
            glReadBuffer(ColorAttachment);
            GLuint destination = 0;
            generate(1, &destination);
            bind(0x8CA9, destination);
            attach(0x8CA9, ColorAttachment, GL_TEXTURE_2D, textures[0], 0);
            glDrawBuffer(ColorAttachment);
            POINT origin{};
            ClientToScreen(window, &origin);
            RECT bounds{};
            DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds));
            int x = std::max(0L, origin.x - bounds.left), y = std::max(0L, origin.y - bounds.top);
            blit(x, y, std::min(x + w, captureWidth), std::min(y + h, captureHeight), 0, 0,
                 widths[0], heights[0], GL_COLOR_BUFFER_BIT, GL_LINEAR);
            bind(Framebuffer, 0);
            remove(1, &destination);
            glFlush();
            unlock(interop, 1, &object);
        } else {
            bind(0x8CA8, 0);
            glReadBuffer(GL_BACK);
            bind(0x8CA9, frame);
            attach(0x8CA9, ColorAttachment, GL_TEXTURE_2D, textures[0], 0);
            glDrawBuffer(ColorAttachment);
            blit(0, 0, w, h, 0, heights[0], widths[0], 0, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        }
        glUseProgram(program);
        glBindVertexArray(vao);
        for (unsigned index = 1; index < 4; ++index)
            Pass(textures[index - 1], textures[index], widths[index], heights[index],
                 widths[index - 1], heights[index - 1], false);
        for (int index = 2; index >= 0; --index)
            Pass(textures[index + 1], textures[index], widths[index], heights[index],
                 widths[index + 1], heights[index + 1], true);
        glBindVertexArray(0);
        glUseProgram(0);
        bind(Framebuffer, 0);
        glDrawBuffer(GL_BACK);
        glReadBuffer(GL_BACK);
        glViewport(0, 0, w, h);
        valid = true;
        updatedAt = GetTickCount64();
        return textures[0];
    }
    ~Impl() {
        StopCapture();
        glDeleteTextures(4, textures.data());
        if (frame && remove)
            remove(1, &frame);
        if (vao)
            glDeleteVertexArrays(1, &vao);
        if (program)
            glDeleteProgram(program);
        if (com)
            CoUninitialize();
    }
};
GpuBlur::GpuBlur() = default;
GpuBlur::~GpuBlur() = default;
unsigned GpuBlur::Frame(HWND window, int width, int height, bool vulkan, bool enabled) {
    if (!enabled) {
        if (impl_)
            impl_->StopCapture();
        return 0;
    }
    try {
        if (!impl_)
            impl_ = std::make_unique<Impl>();
        return impl_->Render(window, width, height, vulkan);
    } catch (...) {
        Shutdown();
        return 0;
    }
}
void GpuBlur::Shutdown() {
    impl_.reset();
}
}
