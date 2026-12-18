#include "capture_filter.hpp"
#include "MinHook.h"
#include <intrin.h>

namespace leon {
constexpr GLenum ReadFramebuffer = 0x8CA8;
constexpr GLenum ReadFramebufferBinding = 0x8CAA;
constexpr GLenum ColorAttachment = 0x8CE0;
constexpr GLenum CompleteFramebuffer = 0x8CD5;
CaptureFilter* CaptureFilter::active_ = nullptr;

bool CaptureFilter::Initialize(SharedState* state) {
    state_ = state;
    address_ = reinterpret_cast<void*>(wglGetProcAddress("glBlitFramebuffer"));
    generate_ = reinterpret_cast<GenFrames>(wglGetProcAddress("glGenFramebuffers"));
    delete_ = reinterpret_cast<DeleteFrames>(wglGetProcAddress("glDeleteFramebuffers"));
    bind_ = reinterpret_cast<BindFrame>(wglGetProcAddress("glBindFramebuffer"));
    attach_ = reinterpret_cast<AttachTexture>(wglGetProcAddress("glFramebufferTexture2D"));
    check_ = reinterpret_cast<CheckFrame>(wglGetProcAddress("glCheckFramebufferStatus"));
    if (!address_ || !generate_ || !delete_ || !bind_ || !attach_ || !check_) {
        address_ = nullptr;
        return false;
    }
    active_ = this;
    if (MH_CreateHook(address_, Copy, reinterpret_cast<void**>(&original_)) != MH_OK) {
        address_ = nullptr;
        return false;
    }
    if (MH_EnableHook(address_) != MH_OK) {
        MH_RemoveHook(address_);
        address_ = nullptr;
        return false;
    }
    return true;
}

bool CaptureFilter::Snapshot(int width, int height) {
    if (!address_)
        return false;
    if (width <= 0 || height <= 0)
        return snapshot_;
    snapshot_ = false;
    if (context_ && context_ != wglGetCurrentContext())
        ReleaseImages(wglGetCurrentDC());
    context_ = wglGetCurrentContext();
    GLint oldFrame = 0, oldRead = 0, oldTexture = 0;
    glGetIntegerv(ReadFramebufferBinding, &oldFrame);
    glGetIntegerv(GL_READ_BUFFER, &oldRead);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTexture);
    bind_(ReadFramebuffer, 0);
    glReadBuffer(GL_BACK);
    if (!texture_)
        glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    if (width_ != width || height_ != height) {
        glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 0, 0, width, height, 0);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        width_ = width;
        height_ = height;
    } else {
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, width, height);
    }
    if (!framebuffer_)
        generate_(1, &framebuffer_);
    bind_(ReadFramebuffer, framebuffer_);
    attach_(ReadFramebuffer, ColorAttachment, GL_TEXTURE_2D, texture_, 0);
    glReadBuffer(ColorAttachment);
    snapshot_ = check_(ReadFramebuffer) == CompleteFramebuffer;
    glBindTexture(GL_TEXTURE_2D, GLuint(oldTexture));
    bind_(ReadFramebuffer, GLuint(oldFrame));
    glReadBuffer(GLenum(oldRead));
    glFlush();
    return snapshot_;
}

void APIENTRY CaptureFilter::Copy(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0,
                                  GLint dx1, GLint dy1, GLbitfield mask, GLenum filter) {
    auto& capture = *active_;
    capture.callbacks_.fetch_add(1, std::memory_order_acq_rel);
    GLint previous = 0;
    bool replace = false;
    HMODULE caller = nullptr;
    if (GetCurrentThreadId() == capture.state_->targetThread && capture.snapshot_ &&
        Read(capture.state_->capture) && wglGetCurrentContext() == capture.context_ &&
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(_ReturnAddress()), &caller) &&
        caller == GetModuleHandleW(L"graphics-hook64.dll")) {
        glGetIntegerv(ReadFramebufferBinding, &previous);
        if (previous == 0) {
            capture.bind_(ReadFramebuffer, capture.framebuffer_);
            replace = true;
        }
    }
    capture.original_(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, mask, filter);
    if (replace) {
        capture.bind_(ReadFramebuffer, GLuint(previous));
        InterlockedIncrement(&capture.state_->captureFrames);
    }
    capture.callbacks_.fetch_sub(1, std::memory_order_acq_rel);
}

void CaptureFilter::ReleaseImages(HDC dc) {
    snapshot_ = false;
    HGLRC previous = wglGetCurrentContext();
    HDC previousDc = wglGetCurrentDC();
    if (context_ && wglMakeCurrent(dc, context_)) {
        if (framebuffer_)
            delete_(1, &framebuffer_);
        if (texture_)
            glDeleteTextures(1, &texture_);
        wglMakeCurrent(previousDc, previous);
    }
    framebuffer_ = texture_ = 0;
    width_ = height_ = 0;
    context_ = nullptr;
}

void CaptureFilter::RemoveHook() {
    if (!address_)
        return;
    MH_DisableHook(address_);
    while (callbacks_.load(std::memory_order_acquire))
        Sleep(1);
    MH_RemoveHook(address_);
    address_ = nullptr;
}

bool CaptureFilter::Available() const {
    return address_ != nullptr;
}
}
