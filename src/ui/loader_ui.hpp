#pragma once
#include "common.hpp"
#include "renderer.hpp"
#include <future>

namespace leon {
class LoaderUi {
  public:
    explicit LoaderUi(HINSTANCE module);
    void Draw(Renderer& renderer);

  private:
    HINSTANCE module_;
    std::vector<Target> targets_;
    DWORD selected_ = 0;
    ULONGLONG refresh_ = 0;
    ImFont* heading_ = nullptr;
    std::vector<std::string> messages_;
    std::future<std::wstring> operation_;
    void Refresh();
    void Start(bool unload);
    void Reset();
    void Message(const std::wstring& text);
};
}
