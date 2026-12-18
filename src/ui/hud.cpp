#include "hud.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace leon {
namespace {
ImU32 Rainbow(float phase, float opacity, float value = .76f) {
    float red, green, blue;
    ImGui::ColorConvertHSVtoRGB(phase - std::floor(phase), .6f, value, red, green, blue);
    return ImGui::ColorConvertFloat4ToU32({red, green, blue, opacity});
}
}
void HudRenderer::Fonts(ImFont* icons, ImFont* bitmap) {
    icons_ = icons;
    small_ = bitmap;
}
ImVec2 HudRenderer::Position(volatile LONG& x, volatile LONG& y, ImVec2 size,
                             ImVec2 fallback) const {
    ImVec2 frame = ImGui::GetIO().DisplaySize;
    return {std::clamp(Read(x) < 0 ? fallback.x : std::round(frame.x * Read(x) / 100000.f), 0.f,
                       std::max(0.f, frame.x - size.x)),
            std::clamp(Read(y) < 0 ? fallback.y : std::round(frame.y * Read(y) / 100000.f), 0.f,
                       std::max(0.f, frame.y - size.y))};
}
bool HudRenderer::Begin(const char* name, SharedState& state, volatile LONG& x, volatile LONG& y,
                        ImVec2& position, ImVec2 size, ImVec2& offset) {
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize(size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    bool open = ImGui::Begin(
        name, nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
            (Read(state.visible) ? ImGuiWindowFlags_None : ImGuiWindowFlags_NoInputs));
    if (open && Read(state.visible)) {
        ImGui::SetCursorScreenPos(position);
        ImGui::InvisibleButton("##drag", size);
        if (ImGui::IsItemActivated())
            offset = {ImGui::GetIO().MousePos.x - position.x,
                      ImGui::GetIO().MousePos.y - position.y};
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(0)) {
            ImVec2 frame = ImGui::GetIO().DisplaySize;
            position = {std::clamp(ImGui::GetIO().MousePos.x - offset.x, 0.f,
                                   std::max(0.f, frame.x - size.x)),
                        std::clamp(ImGui::GetIO().MousePos.y - offset.y, 0.f,
                                   std::max(0.f, frame.y - size.y))};
            Write(x, LONG(std::lround(position.x / frame.x * 100000)));
            Write(y, LONG(std::lround(position.y / frame.y * 100000)));
            ImGui::SetWindowPos(position);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    return open;
}
void HudRenderer::Draw(SharedState& state, WatermarkAnimation& watermark, float scale) {
    bool enabled = Read(state.features.hud) != 0;
    watermarkOpacity_ =
        Animate(watermarkOpacity_, enabled && Read(state.features.hudWatermark) ? 1.f : 0.f, 18);
    ImGui::PushFont(ImGui::GetIO().FontDefault, 14.f);
    if (watermarkOpacity_ > .001f)
        DrawWatermark(state, watermark, scale, WatermarkPosition(state, scale), watermarkOpacity_);
    Keybinds(state, scale);
    Notifications(state, scale);
    ImGui::PopFont();
    if (small_)
        ArrayList(state, scale);
}
void HudRenderer::Notifications(SharedState& state, float scale) {
    for (unsigned index = 0; index < previousModules_.size(); ++index) {
        bool enabled = Read(ModuleValue(state, ModuleId(index))) != 0;
        if (modulesInitialized_ && previousModules_[index] != enabled)
            Notify(state,
                   std::string(ModuleName(ModuleId(index))) + (enabled ? " включен" : " выключен"),
                   enabled ? 1 : 2);
        previousModules_[index] = enabled;
    }
    modulesInitialized_ = true;
    double now = ImGui::GetTime();
    auto messages = ReadNotifications(state, noticeSequence_);
    if (!Read(state.features.hud) || !Read(state.features.hudNotifications)) {
        notices_.clear();
        return;
    }
    for (const auto& message : messages) {
        notices_.push_back({message.text, message.kind, now});
        if (notices_.size() > 5)
            notices_.pop_front();
    }
    while (!notices_.empty() && now - notices_.front().appeared >= 2.8)
        notices_.pop_front();
    if (notices_.empty() && !Read(state.visible))
        return;
    float width = notices_.empty() ? ImGui::CalcTextSize("Notifications").x + 24 * scale : 0;
    for (const auto& notice : notices_)
        width = std::max(width, ImGui::CalcTextSize(notice.text.c_str()).x + 24 * scale);
    ImVec2 size{width, std::max(1.f, float(notices_.size())) * 38 * scale};
    auto frame = ImGui::GetIO().DisplaySize;
    ImVec2 origin = Position(state.notificationsX, state.notificationsY, size,
                             {(frame.x - width) * .5f, frame.y - 170 * scale});
    if (Begin("##hud-notifications", state, state.notificationsX, state.notificationsY, origin,
              size, noticesGrab_)) {
        auto* draw = ImGui::GetWindowDrawList();
        float top = origin.y;
        if (notices_.empty()) {
            DrawHudPanel(draw, origin, {origin.x + width, origin.y + 32 * scale},
                         IM_COL32(23, 23, 25, 235), 12 * scale);
            draw->AddText({origin.x + 12 * scale, origin.y + 8 * scale},
                          IM_COL32(180, 180, 185, 255), "Notifications");
        }
        for (const auto& notice : notices_) {
            float age = float(now - notice.appeared);
            float entering = std::clamp(age / .28f, 0.f, 1.f);
            float leaving = std::clamp((2.8f - age) / .32f, 0.f, 1.f);
            entering = 1 - std::pow(1 - entering, 3.f);
            leaving = leaving * leaving * (3 - 2 * leaving);
            float opacity = entering * leaving;
            float rowWidth = ImGui::CalcTextSize(notice.text.c_str()).x + 24 * scale;
            float left = origin.x + (width - rowWidth) * .5f;
            float rowTop = top + (1 - entering) * 12 * scale;
            DrawHudPanel(draw, {left, rowTop}, {left + rowWidth, rowTop + 32 * scale},
                         IM_COL32(23, 23, 25, int(245 * opacity)), 12 * scale);
            int start = draw->VtxBuffer.Size;
            draw->AddText({left + 12 * scale, rowTop + (32 * scale - ImGui::GetFontSize()) * .5f},
                          IM_COL32(229, 229, 235, int(255 * opacity)), notice.text.c_str());
            if (notice.kind) {
                for (int vertex = start; vertex < draw->VtxBuffer.Size; ++vertex) {
                    auto& value = draw->VtxBuffer[vertex];
                    float wave =
                        .5f + .5f * std::sin(float(now * 2) + (value.pos.x - left) / scale * .025f);
                    ImVec4 first = notice.kind == 1 ? ImVec4{.25f, .47f, .32f, 1}
                                                    : ImVec4{.50f, .23f, .25f, 1};
                    ImVec4 last = notice.kind == 1 ? ImVec4{.49f, .69f, .55f, 1}
                                                   : ImVec4{.73f, .40f, .42f, 1};
                    unsigned alpha = value.col & IM_COL32_A_MASK;
                    value.col =
                        (ImGui::ColorConvertFloat4ToU32({first.x + (last.x - first.x) * wave,
                                                         first.y + (last.y - first.y) * wave,
                                                         first.z + (last.z - first.z) * wave, 1}) &
                         ~IM_COL32_A_MASK) |
                        alpha;
                }
            }
            top += 38 * scale * opacity;
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}
void HudRenderer::Keybinds(SharedState& state, float scale) {
    bool enabled = Read(state.features.hud) && Read(state.features.hudKeybinds);
    float width = 124 * scale, content = 0;
    int rows = 0;
    std::array<std::string, unsigned(ModuleId::Count)> bindings;
    for (unsigned index = 0; index < unsigned(ModuleId::Count); ++index) {
        ModuleId module = ModuleId(index);
        LONG key = Read(ModuleBinding(state, module).key);
        bool active = Read(ModuleValue(state, module)) && key;
        keys_[index] = Animate(keys_[index], active ? 1.f : 0.f, 18);
        if (active)
            ++rows;
        if (keys_[index] <= .001f)
            continue;
        bindings[index] = "[" + KeyName(key) + "]";
        width = std::max(width, 32 * scale + ImGui::CalcTextSize(ModuleName(module)).x +
                                    ImGui::CalcTextSize(bindings[index].c_str()).x);
        content += 22 * scale * keys_[index];
    }
    Write(state.hudKeybindRows, enabled ? rows : 0);
    keysOpacity_ =
        Animate(keysOpacity_, enabled && (Read(state.visible) || content > .1f) ? 1.f : 0.f, 18);
    if (keysOpacity_ <= .001f)
        return;
    keysWidth_ = keysWidth_ == 0 ? width : Animate(keysWidth_, width, 18);
    float expansion = std::min(content / (22 * scale), 1.f);
    float header = (32 - 4 * expansion) * scale;
    float bottom = 6 * scale * expansion;
    ImVec2 size{keysWidth_, header + content + bottom};
    ImVec2 origin = Position(state.keybindsX, state.keybindsY, size, {16 * scale, 64 * scale});
    if (Begin("##hud-keybinds", state, state.keybindsX, state.keybindsY, origin, size, keysGrab_)) {
        auto* draw = ImGui::GetWindowDrawList();
        int start = draw->VtxBuffer.Size;
        DrawHudPanel(draw, {origin.x + 1, origin.y + 1},
                     {origin.x + size.x - 1, origin.y + size.y - 1}, IM_COL32(23, 23, 23, 255),
                     15 * scale);
        draw->AddRect({origin.x + 1, origin.y + 1}, {origin.x + size.x - 1, origin.y + size.y - 1},
                      IM_COL32(55, 55, 55, 255), 15 * scale);
        if (icons_) {
            constexpr const char* keyboard = "\uF6D1";
            float fontSize = 19 * scale;
            ImVec2 glyph = icons_->CalcTextSizeA(fontSize, FLT_MAX, 0, keyboard);
            draw->AddText(
                icons_, fontSize,
                {origin.x + 21 * scale - glyph.x * .5f, origin.y + (header - glyph.y) * .5f},
                IM_COL32(230, 230, 230, 255), keyboard);
        }
        draw->AddLine({origin.x + 37 * scale, origin.y + header * .5f - 6 * scale},
                      {origin.x + 37 * scale, origin.y + header * .5f + 6 * scale},
                      IM_COL32(75, 75, 75, 255));
        draw->AddText({origin.x + 46 * scale, origin.y + (header - ImGui::GetFontSize()) * .5f},
                      IM_COL32(235, 235, 235, 255), "Keybinds");
        float y = origin.y + header;
        for (unsigned index = 0; index < keys_.size(); ++index) {
            float progress = keys_[index];
            if (progress <= .001f)
                continue;
            ImU32 color = IM_COL32(227, 227, 231, int(progress * 255));
            draw->PushClipRect({origin.x, y}, {origin.x + size.x, y + 22 * scale * progress}, true);
            float baseline = y + (22 * scale - ImGui::GetFontSize()) * .5f;
            draw->AddText({origin.x + 12 * scale + (1 - progress) * 6 * scale, baseline}, color,
                          ModuleName(ModuleId(index)));
            float right =
                origin.x + size.x - 12 * scale - ImGui::CalcTextSize(bindings[index].c_str()).x;
            draw->AddText({right, baseline}, IM_COL32(162, 162, 170, int(progress * 255)),
                          bindings[index].c_str());
            draw->PopClipRect();
            y += 22 * scale * progress;
        }
        FadeVertices(draw, start, keysOpacity_);
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}
void HudRenderer::ArrayList(SharedState& state, float scale) {
    bool enabled = Read(state.features.hud) && Read(state.features.hudArrayList);
    std::array<unsigned, unsigned(ModuleId::Count)> order;
    std::array<float, unsigned(ModuleId::Count)> widths;
    ImGui::PushFont(small_, 10.f);
    float width = 0, height = 0;
    int rows = 0;
    for (unsigned index = 0; index < order.size(); ++index) {
        order[index] = index;
        bool active = Read(ModuleValue(state, ModuleId(index))) != 0;
        float step = std::min(ImGui::GetIO().DeltaTime, .05f) / .1f;
        array_[index] = std::clamp(array_[index] + (active ? step : -step), 0.f, 1.f);
        widths[index] = ImGui::CalcTextSize(ModuleName(ModuleId(index))).x;
        if (active)
            ++rows;
        if (array_[index] > .001f) {
            width = std::max(width, widths[index] + 16 * scale);
            height += 15 * scale * array_[index];
        }
    }
    Write(state.hudArrayRows, enabled ? rows : 0);
    arrayOpacity_ = Animate(arrayOpacity_, enabled && height > .1f ? 1.f : 0.f, 32);
    if (arrayOpacity_ <= .001f) {
        ImGui::PopFont();
        return;
    }
    std::stable_sort(order.begin(), order.end(), [&](unsigned first, unsigned second) {
        return widths[first] > widths[second];
    });
    arrayWidth_ = width;
    ImVec2 size{std::ceil(arrayWidth_), std::ceil(std::max(15 * scale, height))};
    ImVec2 frame = ImGui::GetIO().DisplaySize;
    ImVec2 origin = Position(state.arrayListX, state.arrayListY, size,
                             {frame.x - size.x - 16 * scale, 16 * scale});
    if (Begin("##hud-arraylist", state, state.arrayListX, state.arrayListY, origin, size,
              arrayGrab_)) {
        auto* draw = ImGui::GetWindowDrawList();
        bool leftAligned = origin.x + size.x * .5f < frame.x * .5f;
        float y = 0;
        float phase = float(ImGui::GetTime() * .035);
        for (unsigned index : order) {
            float progress = array_[index];
            if (progress <= .001f)
                continue;
            float rowWidth = std::ceil(widths[index] + 16 * scale);
            float left =
                leftAligned ? std::round(origin.x) : std::round(origin.x + size.x) - rowWidth;
            float right = left + rowWidth;
            float top = std::round(origin.y + y);
            y += 15 * scale * progress;
            float bottom = std::round(origin.y + y);
            if (bottom <= top)
                continue;
            float opacity = progress * arrayOpacity_;
            draw->PushClipRect({std::floor(origin.x), top}, {std::ceil(origin.x + size.x), bottom},
                               true);
            DrawHudPanel(draw, {left, top}, {right, bottom},
                         IM_COL32(16, 18, 21, int(224 * arrayOpacity_)));
            int start = draw->VtxBuffer.Size;
            ImVec2 text{left + (leftAligned ? 9 : 7) * scale +
                            (1 - progress) * (leftAligned ? -6 : 6) * scale,
                        std::round(top + (15 * scale - ImGui::GetFontSize()) * .5f)};
            draw->AddText({text.x + scale, text.y + scale}, IM_COL32(0, 0, 0, int(180 * opacity)),
                          ModuleName(ModuleId(index)));
            start = draw->VtxBuffer.Size;
            draw->AddText(text, IM_COL32(255, 255, 255, int(255 * opacity)),
                          ModuleName(ModuleId(index)));
            for (int vertex = start; vertex < draw->VtxBuffer.Size; ++vertex) {
                auto& value = draw->VtxBuffer[vertex];
                unsigned alpha = (value.col >> IM_COL32_A_SHIFT) & 255;
                value.col =
                    (Rainbow(phase + value.pos.y / scale * .002f + value.pos.x / scale * .0014f,
                             1) &
                     ~IM_COL32_A_MASK) |
                    (alpha << IM_COL32_A_SHIFT);
            }
            ImU32 first = Rainbow(phase + top / scale * .002f, arrayOpacity_, .6f);
            ImU32 last = Rainbow(phase + bottom / scale * .002f, arrayOpacity_, .6f);
            float edgeWidth = std::max(1.f, std::round(2 * scale));
            float edge = leftAligned ? left : right - edgeWidth;
            draw->AddRectFilledMultiColor({edge, top}, {edge + edgeWidth, bottom}, first, first,
                                          last, last);
            draw->PopClipRect();
        }
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopFont();
}
}
