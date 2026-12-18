#include "widgets.hpp"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace leon {
namespace {
ImTextureID hudBackdrop = 0;
ImVec2 hudBackdropSize{};
}
void SetHudBackdrop(ImTextureID texture, ImVec2 size) {
    hudBackdrop = texture;
    hudBackdropSize = size;
}
void DrawHudPanel(ImDrawList* draw, ImVec2 minimum, ImVec2 maximum, ImU32 tint, float rounding) {
    unsigned alpha = tint >> IM_COL32_A_SHIFT;
    if (hudBackdrop && hudBackdropSize.x > 0 && hudBackdropSize.y > 0) {
        draw->AddImageRounded(hudBackdrop, minimum, maximum,
                              {minimum.x / hudBackdropSize.x, minimum.y / hudBackdropSize.y},
                              {maximum.x / hudBackdropSize.x, maximum.y / hudBackdropSize.y},
                              IM_COL32(255, 255, 255, alpha), rounding);
        alpha = unsigned(alpha * .42f);
        tint = (tint & ~IM_COL32_A_MASK) | (alpha << IM_COL32_A_SHIFT);
    }
    draw->AddRectFilled(minimum, maximum, tint, rounding);
}
float Animate(float current, float target, float speed) {
    return current + (target - current) * (1.f - std::exp(-ImGui::GetIO().DeltaTime * speed));
}
bool IosSwitch(const char* id, ImVec2 position, float scale, bool value, float& animation,
               bool enabled) {
    ImGui::SetCursorScreenPos(position);
    ImGui::BeginDisabled(!enabled);
    bool clicked = ImGui::InvisibleButton(id, {48 * scale, 27 * scale});
    ImGui::EndDisabled();
    animation = Animate(animation, value ? 1.f : 0.f);
    auto* draw = ImGui::GetWindowDrawList();
    ImVec4 off{.25f, .25f, .27f, 1.f}, on{.20f, .78f, .35f, 1.f};
    ImVec4 color{off.x + (on.x - off.x) * animation, off.y + (on.y - off.y) * animation,
                 off.z + (on.z - off.z) * animation, enabled ? 1.f : .35f};
    draw->AddRectFilled(position, {position.x + 48 * scale, position.y + 27 * scale},
                        ImGui::ColorConvertFloat4ToU32(color), 13.5f * scale);
    ImVec2 center{position.x + (13.5f + 21.f * animation) * scale, position.y + 13.5f * scale};
    draw->AddCircleFilled({center.x, center.y + scale}, 11.5f * scale, IM_COL32(0, 0, 0, 30));
    draw->AddCircleFilled(center, 11.5f * scale, IM_COL32(255, 255, 255, enabled ? 255 : 100));
    if (ImGui::IsItemHovered() && enabled)
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return clicked && enabled;
}
namespace {
float SliderValue(ImVec2 position, float width, float scale, float minimum, float maximum,
                  float step) {
    float amount = std::clamp(
        (ImGui::GetIO().MousePos.x - position.x - 9 * scale) / (width - 18 * scale), 0.f, 1.f);
    float value = minimum + (maximum - minimum) * amount;
    if (step > 0)
        value = minimum + std::round((value - minimum) / step) * step;
    return std::clamp(value, minimum, maximum);
}
void Track(ImVec2 position, float width, float scale, float first, float last) {
    auto* draw = ImGui::GetWindowDrawList();
    float left = position.x + 9 * scale, y = position.y + 12 * scale;
    float length = width - 18 * scale;
    draw->AddLine({left, y}, {left + length, y}, IM_COL32(65, 65, 68, 255), 4 * scale);
    draw->AddLine({left + first * length, y}, {left + last * length, y}, IM_COL32(52, 199, 89, 255),
                  4 * scale);
}
void Thumb(ImVec2 position, float width, float scale, float amount, float active) {
    auto* draw = ImGui::GetWindowDrawList();
    ImVec2 center{position.x + 9 * scale + (width - 18 * scale) * amount, position.y + 12 * scale};
    if (active > .001f)
        draw->AddCircleFilled(center, 13 * scale, IM_COL32(52, 199, 89, int(32 * active)));
    draw->AddCircleFilled({center.x, center.y + scale}, 8.5f * scale, IM_COL32(0, 0, 0, 40));
    draw->AddCircleFilled(center, (8.5f + active * .75f) * scale, IM_COL32(255, 255, 255, 255));
}
}
bool IosSlider(const char* id, ImVec2 position, float width, float scale, float& value,
               float minimum, float maximum, float step) {
    ImGui::SetCursorScreenPos(position);
    ImGui::InvisibleButton(id, {width, 24 * scale});
    ImGuiStorage* storage = ImGui::GetStateStorage();
    ImGuiID anchor = ImGui::GetID(id);
    if (ImGui::IsItemActivated()) {
        storage->SetFloat(anchor, position.x);
        storage->SetFloat(anchor + 1, width);
        storage->SetFloat(anchor + 2, scale);
    }
    float previous = value;
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(0))
        value = SliderValue({storage->GetFloat(anchor), position.y}, storage->GetFloat(anchor + 1),
                            storage->GetFloat(anchor + 2), minimum, maximum, step);
    float amount = (value - minimum) / (maximum - minimum);
    float displayed = ImGui::IsItemActive()
                          ? amount
                          : Animate(storage->GetFloat(anchor + 3, amount), amount, 24.f);
    storage->SetFloat(anchor + 3, displayed);
    float active = Animate(storage->GetFloat(anchor + 4), ImGui::IsItemActive() ? 1.f : 0.f, 22.f);
    storage->SetFloat(anchor + 4, active);
    Track(position, width, scale, 0.f, displayed);
    Thumb(position, width, scale, displayed, active);
    return previous != value;
}
bool IosRangeSlider(const char* id, ImVec2 position, float width, float scale, float& lower,
                    float& upper, float minimum, float maximum, float step) {
    ImGui::PushID(id);
    ImGui::SetCursorScreenPos(position);
    ImGui::InvisibleButton("##range", {width, 24 * scale});
    float pointer = SliderValue(position, width, scale, minimum, maximum, step);
    ImGuiStorage* storage = ImGui::GetStateStorage();
    ImGuiID selection = ImGui::GetID("##thumb");
    if (ImGui::IsItemActivated()) {
        storage->SetInt(selection,
                        lower == upper
                            ? (pointer < lower ? 0 : 1)
                            : (std::abs(pointer - lower) < std::abs(pointer - upper) ? 0 : 1));
        storage->SetFloat(selection + 1, position.x);
        storage->SetFloat(selection + 2, width);
        storage->SetFloat(selection + 3, scale);
    }
    float oldLower = lower, oldUpper = upper;
    if (ImGui::IsItemActive() && ImGui::IsMouseDown(0)) {
        pointer = SliderValue({storage->GetFloat(selection + 1), position.y},
                              storage->GetFloat(selection + 2), storage->GetFloat(selection + 3),
                              minimum, maximum, step);
        if (storage->GetInt(selection) == 0)
            lower = std::clamp(pointer, minimum, upper);
        else
            upper = std::clamp(pointer, lower, maximum);
    }
    float first = (lower - minimum) / (maximum - minimum);
    float last = (upper - minimum) / (maximum - minimum);
    Track(position, width, scale, first, last);
    Thumb(position, width, scale, first, ImGui::IsItemActive() && storage->GetInt(selection) == 0);
    Thumb(position, width, scale, last, ImGui::IsItemActive() && storage->GetInt(selection) == 1);
    ImGui::PopID();
    return oldLower != lower || oldUpper != upper;
}
bool CompactButton(const char* id, const char* label, ImVec2 position, ImVec2 size, bool selected) {
    ImGui::SetCursorScreenPos(position);
    bool clicked = ImGui::InvisibleButton(id, size);
    bool hovered = ImGui::IsItemHovered();
    ImGuiStorage* storage = ImGui::GetStateStorage();
    ImGuiID animationId = ImGui::GetID(id) ^ 0x573BF29C;
    float shade = Animate(storage->GetFloat(animationId),
                          selected  ? 1.f
                          : hovered ? .57f
                                    : 0.f,
                          22.f);
    storage->SetFloat(animationId, shade);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(
        position, {position.x + size.x, position.y + size.y},
        IM_COL32(int(35 + 30 * shade), int(35 + 30 * shade), int(37 + 31 * shade), 255),
        size.y * .25f);
    ImVec2 text = ImGui::CalcTextSize(label);
    draw->AddText({std::round(position.x + (size.x - text.x) * .5f),
                   std::round(position.y + (size.y - text.y) * .5f)},
                  IM_COL32(240, 240, 240, 255), label);
    return clicked;
}
void DrawSettingsIcon(ImDrawList* draw, ImVec2 center, float size, ImU32 color) {
    center = {std::round(center.x), std::round(center.y)};
    constexpr float pi = 3.14159265358979323846f;
    float radius = size * .43f;
    for (unsigned tooth = 0; tooth < 8; ++tooth) {
        for (unsigned point = 0; point < 4; ++point) {
            constexpr float angles[]{-.28f, -.18f, .18f, .28f};
            float angle = (tooth + angles[point]) * pi / 4.f;
            float length = radius * (point == 0 || point == 3 ? .78f : 1.f);
            draw->PathLineTo(
                {center.x + std::cos(angle) * length, center.y + std::sin(angle) * length});
        }
    }
    draw->PathStroke(color, ImDrawFlags_Closed, size * .085f);
    draw->AddCircle(center, size * .17f, color, 24, size * .085f);
}
void DrawCloseIcon(ImDrawList* draw, ImVec2 center, float size, ImU32 color) {
    center = {std::round(center.x), std::round(center.y)};
    float radius = size * .40f, halfStroke = size * .065f;
    ImVec2 points[]{{-halfStroke, -radius}, {halfStroke, -radius},  {halfStroke, -halfStroke},
                    {radius, -halfStroke},  {radius, halfStroke},   {halfStroke, halfStroke},
                    {halfStroke, radius},   {-halfStroke, radius},  {-halfStroke, halfStroke},
                    {-radius, halfStroke},  {-radius, -halfStroke}, {-halfStroke, -halfStroke}};
    for (auto& point : points)
        point = {center.x + (point.x - point.y) * .70710678f,
                 center.y + (point.x + point.y) * .70710678f};
    draw->AddConcavePolyFilled(points, IM_ARRAYSIZE(points), color);
}
void DrawPowerIcon(ImDrawList* draw, ImVec2 center, float size, ImU32 color) {
    float thickness = size * .09f;
    float radius = size * .37f;
    constexpr float pi = 3.14159265358979323846f;
    draw->PathArcTo(center, radius, -pi / 3.f, pi * 4.f / 3.f, 48);
    draw->PathStroke(color, 0, thickness);
    ImVec2 first{center.x, center.y - size * .48f};
    ImVec2 last{center.x, center.y - size * .06f};
    draw->AddLine(first, last, color, thickness);
    draw->AddCircleFilled(first, thickness * .5f, color);
    draw->AddCircleFilled(last, thickness * .5f, color);
}
bool SettingsButton(const char* id, ImVec2 position, float scale) {
    bool clicked = CompactButton(id, "", position, {25 * scale, 25 * scale});
    DrawSettingsIcon(ImGui::GetWindowDrawList(),
                     {position.x + 12.5f * scale, position.y + 12.5f * scale}, 17 * scale,
                     IM_COL32(210, 210, 214, 255));
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return clicked;
}
void FadeVertices(ImDrawList* draw, int start, float opacity) {
    opacity = std::clamp(opacity, 0.f, 1.f);
    for (int index = start; index < draw->VtxBuffer.Size; ++index) {
        ImU32 color = draw->VtxBuffer[index].col;
        unsigned alpha = (color >> IM_COL32_A_SHIFT) & 255;
        draw->VtxBuffer[index].col =
            (color & ~IM_COL32_A_MASK) | (ImU32(alpha * opacity) << IM_COL32_A_SHIFT);
    }
}
}
