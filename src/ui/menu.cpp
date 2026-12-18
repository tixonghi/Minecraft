#include "menu.hpp"
#include "leon_outline.hpp"
#include "settings.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <cmath>

namespace leon {
namespace {
float Approach(float value, float target, float speed) {
    return value + (target - value) * (1.f - std::exp(-ImGui::GetIO().DeltaTime * speed));
}

ImU32 White(float opacity = 1.f) {
    return IM_COL32(240, 240, 240, int(255 * opacity));
}

}

void LeonLogo(ImDrawList* draw, ImVec2 center, float height, float opacity) {
    float scale = height / 164.f;
    ImVec2 origin{center.x - 52.f * scale, center.y - height * .5f};
    auto point = [&](float x, float y) {
        return ImVec2{origin.x + x * scale, origin.y + y * scale};
    };

    ImVec2 start{};
    for (const auto& command : kLeonOutline) {
        const auto& v = command.values;
        switch (command.operation) {
        case IconOperation::Move:
            start = point(v[0], v[1]);
            draw->PathClear();
            draw->PathLineTo(start);
            break;
        case IconOperation::Line:
            draw->PathLineTo(point(v[0], v[1]));
            break;
        case IconOperation::Curve:
            draw->PathBezierCubicCurveTo(point(v[0], v[1]), point(v[2], v[3]), point(v[4], v[5]));
            break;
        case IconOperation::Close:
            draw->PathLineTo(start);
            break;
        case IconOperation::Stroke:
            draw->PathStroke(White(opacity), 0, std::max(.9f, 3.4f * scale));
            break;
        }
    }
}

float WatermarkWidth(const SharedState& state, float scale) {
    const char* name = Read(state.telemetryValid) ? state.playerName : "Minecraft";
    std::string fps = Read(state.telemetryValid)
                          ? std::to_string(std::clamp(int(Read(state.gameFps)), 0, 9999))
                          : "?";
    return std::ceil(75 * scale + ImGui::CalcTextSize(name).x + ImGui::CalcTextSize(fps.c_str()).x +
                     ImGui::CalcTextSize("fps").x);
}
ImVec2 WatermarkPosition(SharedState& state, float scale) {
    ImVec2 frame = ImGui::GetIO().DisplaySize;
    float availableX = std::max(0.f, frame.x - WatermarkWidth(state, scale));
    float availableY = std::max(0.f, frame.y - 32 * scale);
    auto coordinate = [](LONG value, float size, float available, float margin) {
        return value < 0 ? std::min(margin, available)
                         : std::clamp(std::round(size * value / 100000.f), 0.f, available);
    };
    return {coordinate(Read(state.watermarkX), frame.x, availableX, 16 * scale),
            coordinate(Read(state.watermarkY), frame.y, availableY, 16 * scale)};
}
void DrawWatermark(SharedState& state, WatermarkAnimation& animation, float scale, ImVec2 origin,
                   float opacity) {
    bool valid = Read(state.telemetryValid) != 0;
    const char* name = valid ? state.playerName : "Minecraft";
    int fps = std::clamp(int(Read(state.gameFps)), 0, 9999);
    if (animation.fps != fps) {
        animation.previousFps = animation.fps < 0 ? fps : animation.fps;
        animation.fps = fps;
        animation.progress = 0.f;
    }
    animation.progress = std::min(1.f, animation.progress + ImGui::GetIO().DeltaTime / .26f);
    float progress = animation.progress;
    float eased = progress * progress * (3.f - 2.f * progress);
    float targetWidth = WatermarkWidth(state, scale);
    animation.width =
        animation.width == 0 ? targetWidth : Approach(animation.width, targetWidth, 18.f);
    float width = animation.width;
    ImGui::SetNextWindowPos(origin);
    ImGui::SetNextWindowSize({width, 32 * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("##watermark", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoFocusOnAppearing |
                     (Read(state.visible) ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoInputs));
    if (Read(state.visible)) {
        ImGui::SetCursorScreenPos(origin);
        ImGui::InvisibleButton("##drag", {width, 32 * scale});
        if (ImGui::IsItemActivated())
            animation.grabOffset = {ImGui::GetIO().MousePos.x - origin.x,
                                    ImGui::GetIO().MousePos.y - origin.y};
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(0)) {
            ImVec2 frame = ImGui::GetIO().DisplaySize;
            float availableX = std::max(0.f, frame.x - width);
            float availableY = std::max(0.f, frame.y - 32 * scale);
            origin = {
                std::clamp(ImGui::GetIO().MousePos.x - animation.grabOffset.x, 0.f, availableX),
                std::clamp(ImGui::GetIO().MousePos.y - animation.grabOffset.y, 0.f, availableY)};
            Write(state.watermarkX, LONG(std::lround(origin.x / frame.x * 100000)));
            Write(state.watermarkY, LONG(std::lround(origin.y / frame.y * 100000)));
            ImGui::SetWindowPos(origin);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    animation.position = origin;
    auto* draw = ImGui::GetWindowDrawList();
    int firstVertex = draw->VtxBuffer.Size;
    auto at = [&](float x, float y) { return ImVec2{origin.x + x, origin.y + y}; };
    DrawHudPanel(draw, at(1, 1), at(width - 1, 32 * scale - 1), IM_COL32(23, 23, 23, 255),
                 16 * scale);
    draw->AddRect(at(1, 1), at(width - 1, 32 * scale - 1), IM_COL32(55, 55, 55, 255), 16 * scale);
    LeonLogo(draw, at(17 * scale, 16 * scale), 25 * scale, .9f);
    float baseline = std::round((32 * scale - ImGui::GetFontSize()) * .5f);
    draw->AddLine(at(33 * scale, 10 * scale), at(33 * scale, 22 * scale),
                  IM_COL32(75, 75, 75, 255));
    draw->AddText(at(42 * scale, baseline), White(.94f), name);
    float divider = std::round(50 * scale + ImGui::CalcTextSize(name).x);
    draw->AddLine(at(divider, 10 * scale), at(divider, 22 * scale), IM_COL32(75, 75, 75, 255));
    float numberX = divider + 9 * scale;
    std::string previous = std::to_string(animation.previousFps);
    std::string current = valid ? std::to_string(animation.fps) : "?";
    float currentWidth = ImGui::CalcTextSize(current.c_str()).x;
    float previousWidth = ImGui::CalcTextSize(previous.c_str()).x;
    float numberWidth = previousWidth + (currentWidth - previousWidth) * eased;
    draw->PushClipRect(at(numberX, 4 * scale),
                       at(numberX + std::max(previousWidth, currentWidth) + scale, 28 * scale),
                       true);
    size_t columns = std::max(previous.size(), current.size());
    for (size_t index = 0; index < columns; ++index) {
        int oldIndex = int(index) - int(columns - previous.size());
        int newIndex = int(index) - int(columns - current.size());
        char oldDigit[]{oldIndex >= 0 ? previous[oldIndex] : ' ', 0};
        char newDigit[]{newIndex >= 0 ? current[newIndex] : ' ', 0};
        float oldX = oldIndex < 0
                         ? 0.f
                         : ImGui::CalcTextSize(previous.c_str(), previous.c_str() + oldIndex).x;
        float newX =
            newIndex < 0 ? 0.f : ImGui::CalcTextSize(current.c_str(), current.c_str() + newIndex).x;
        ImVec2 position = at(numberX + oldX + (newX - oldX) * eased, baseline);
        if (!valid) {
            draw->AddText(position, White(.65f), "?");
        } else if (oldDigit[0] == newDigit[0] || progress == 1.f) {
            draw->AddText(position, White(), newDigit);
        } else {
            draw->AddText({position.x, position.y - eased * 14 * scale}, White(1.f - eased),
                          oldDigit);
            draw->AddText({position.x, position.y + (1.f - eased) * 14 * scale}, White(eased),
                          newDigit);
        }
    }
    draw->PopClipRect();
    draw->AddText(at(numberX + numberWidth + 4 * scale, baseline), White(.56f), "fps");
    FadeVertices(draw, firstVertex, opacity);
    ImGui::End();
    ImGui::PopStyleVar(2);
}
}
