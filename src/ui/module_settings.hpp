#pragma once
#include "common.hpp"
#include "settings.hpp"
#include "imgui.h"
#include <utility>

namespace leon {
bool HasModuleSettings(ModuleId module);
void OpenModuleSettings(ImVec2 anchor);
void DrawModuleSettings(SharedState& state, ModuleId module, float scale, float opacity);
void SetItemCatalog(std::vector<std::pair<std::string, std::string>> entries);
}
