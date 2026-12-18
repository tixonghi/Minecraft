#pragma once
#include "common.hpp"

namespace leon {
bool ResetInstances(const std::vector<DWORD>& processes, std::wstring& error);
bool ResetApplication(std::wstring& error);
}
