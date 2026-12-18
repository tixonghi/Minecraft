#pragma once
#include "common.hpp"
#include <memory>

namespace leon {
class GpuBlur {
  public:
    GpuBlur();
    ~GpuBlur();
    unsigned Frame(HWND window, int width, int height, bool vulkan, bool enabled);
    void Shutdown();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
