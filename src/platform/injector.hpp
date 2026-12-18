#pragma once
#include "common.hpp"
namespace leon {
bool IsModuleLoaded(DWORD pid, const wchar_t* name);
bool Inject(DWORD pid, std::wstring& error);
bool Unload(DWORD pid, std::wstring& error);
class StateView {
  public:
    HANDLE mapping = nullptr;
    SharedState* state = nullptr;
    explicit StateView(DWORD pid);
    ~StateView();
    StateView(const StateView&) = delete;
};
}
