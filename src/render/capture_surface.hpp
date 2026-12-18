#pragma once
#include "common.hpp"
#include <GL/gl.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

namespace leon {
class CaptureSurface {
  public:
    bool Initialize(HMODULE module, HWND owner);
    bool Begin(int width, int height, bool force = false);
    bool Present();
    void Hide();
    void Shutdown();
    void BindGame();
    void BindOverlay();
    bool Available() const;
    DWORD Error() const;
    HWND Window() const;
    bool Skipped() const;
    bool SetProtected(bool enabled);

  private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM word, LPARAM value);
    bool Resize(int width, int height);
    void ReleaseSize();
    using OpenDevice = HANDLE(WINAPI*)(void*);
    using CloseDevice = BOOL(WINAPI*)(HANDLE);
    using RegisterObject = HANDLE(WINAPI*)(HANDLE, void*, GLuint, GLenum, GLenum);
    using UnregisterObject = BOOL(WINAPI*)(HANDLE, HANDLE);
    using LockObjects = BOOL(WINAPI*)(HANDLE, GLint, HANDLE*);
    using GenFrames = void(APIENTRY*)(GLsizei, GLuint*);
    using DeleteFrames = void(APIENTRY*)(GLsizei, const GLuint*);
    using BindFrame = void(APIENTRY*)(GLenum, GLuint);
    using AttachTexture = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
    using CheckFrame = GLenum(APIENTRY*)(GLenum);
    HMODULE module_ = nullptr;
    HWND owner_ = nullptr;
    HWND window_ = nullptr;
    HANDLE interop_ = nullptr;
    HANDLE object_ = nullptr;
    OpenDevice open_ = nullptr;
    CloseDevice close_ = nullptr;
    RegisterObject register_ = nullptr;
    UnregisterObject unregister_ = nullptr;
    LockObjects lock_ = nullptr;
    LockObjects unlock_ = nullptr;
    GenFrames generate_ = nullptr;
    DeleteFrames delete_ = nullptr;
    BindFrame bind_ = nullptr;
    AttachTexture attach_ = nullptr;
    CheckFrame check_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> immediate_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture_;
    Microsoft::WRL::ComPtr<IDCompositionSurface> surface_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> composition_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> target_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> visual_;
    GLuint textureName_ = 0;
    GLuint framebuffer_ = 0;
    int width_ = 0;
    int height_ = 0;
    DWORD error_ = 0;
    RECT placement_{};
    bool initialized_ = false;
    bool locked_ = false;
    bool shown_ = false;
    bool skipped_ = false;
    bool protected_ = true;
    HMONITOR monitor_ = nullptr;
    LONGLONG nextFrame_ = 0;
    LONGLONG frameInterval_ = 0;
};
}
