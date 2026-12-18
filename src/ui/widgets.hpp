#pragma once
#include "imgui.h"

namespace leon {
float Animate(float current, float target, float speed = 20.f);
bool IosSwitch(const char* id, ImVec2 position, float scale, bool value, float& animation,
               bool enabled = true);
bool IosSlider(const char* id, ImVec2 position, float width, float scale, float& value,
               float minimum, float maximum, float step = 0.f);
bool IosRangeSlider(const char* id, ImVec2 position, float width, float scale, float& lower,
                    float& upper, float minimum, float maximum, float step = 0.f);
bool CompactButton(const char* id, const char* label, ImVec2 position, ImVec2 size,
                   bool selected = false);
void DrawSettingsIcon(ImDrawList* draw, ImVec2 center, float size, ImU32 color);
void DrawCloseIcon(ImDrawList* draw, ImVec2 center, float size, ImU32 color);
void DrawPowerIcon(ImDrawList* draw, ImVec2 center, float size, ImU32 color);
bool SettingsButton(const char* id, ImVec2 position, float scale);
void FadeVertices(ImDrawList* draw, int start, float opacity);
void SetHudBackdrop(ImTextureID texture, ImVec2 size);
void DrawHudPanel(ImDrawList* draw, ImVec2 minimum, ImVec2 maximum, ImU32 tint, float rounding = 0);
}
