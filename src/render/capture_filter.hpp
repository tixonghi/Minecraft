#pragma once
#include "common.hpp"
#include <atomic>
#include <gl/GL.h>

namespace leon {
class CaptureFilter {
  public:
    bool Initialize(SharedState* state);
    bool Snapshot(int width, int height);
    void ReleaseImages(HDC dc);
    void RemoveHook();
    bool Available() const;

  private:
    using Blit = void(APIENTRY*)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield,
                                 GLenum);
    using GenFrames = void(APIENTRY*)(GLsizei, GLuint*);
    using DeleteFrames = void(APIENTRY*)(GLsizei, const GLuint*);
    using BindFrame = void(APIENTRY*)(GLenum, GLuint);
    using AttachTexture = void(APIENTRY*)(GLenum, GLenum, GLenum, GLuint, GLint);
    using CheckFrame = GLenum(APIENTRY*)(GLenum);
    static CaptureFilter* active_;
    static void APIENTRY Copy(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0,
                              GLint dx1, GLint dy1, GLbitfield mask, GLenum filter);
    SharedState* state_ = nullptr;
    HGLRC context_ = nullptr;
    GLuint texture_ = 0;
    GLuint framebuffer_ = 0;
    int width_ = 0;
    int height_ = 0;
    bool snapshot_ = false;
    void* address_ = nullptr;
    Blit original_ = nullptr;
    GenFrames generate_ = nullptr;
    DeleteFrames delete_ = nullptr;
    BindFrame bind_ = nullptr;
    AttachTexture attach_ = nullptr;
    CheckFrame check_ = nullptr;
    std::atomic<LONG> callbacks_{0};
};
}
