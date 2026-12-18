#pragma once
#include "common.hpp"
#include "imgui.h"
#include "settings.hpp"
#include <array>

namespace leon {
struct MenuAnimation {
    std::array<float, unsigned(ModuleId::Count)> switches{};
    float selectedRow = 70.f;
    float content = 1.f;
    int previousTab = 0;
};
void LeonLogo(ImDrawList* draw, ImVec2 center, float height, float opacity = 1.f);
void DrawMenu(SharedState& state, MenuAnimation& animation, float scale, ImVec2 origin = {},
              float opacity = 1.f, bool captureSupported = true);
struct WatermarkAnimation {
    int fps = -1;
    int previousFps = -1;
    float progress = 1.f;
    float width = 0.f;
    ImVec2 position{};
    ImVec2 grabOffset{};
};
float WatermarkWidth(const SharedState& state, float scale);
ImVec2 WatermarkPosition(SharedState& state, float scale);
void DrawWatermark(SharedState& state, WatermarkAnimation& animation, float scale,
                   ImVec2 origin = {}, float opacity = 1.f);
}
