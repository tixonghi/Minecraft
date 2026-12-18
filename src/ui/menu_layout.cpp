#include "menu.hpp"
#include "module_settings.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <cmath>

namespace leon {
namespace {
ImU32 TextColor(float opacity = 1.f) {
    return IM_COL32(240, 240, 243, int(opacity * 255));
}
bool Hit(const char* id, ImVec2 position, ImVec2 size) {
    ImGui::SetCursorScreenPos(position);
    bool clicked = ImGui::InvisibleButton(id, size);
    if (ImGui::IsItemHovered())
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return clicked;
}
void BindingPopup(SharedState& state, ModuleId module, float scale, float opacity) {
    auto* storage = ImGui::GetStateStorage();
    float appeared = storage->GetFloat(ImGui::GetID("##bind-start"));
    float fade = std::clamp(float(ImGui::GetTime()) - appeared, 0.f, .14f) / .14f;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(20, 20, 22, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(58, 58, 63, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 11 * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10 * scale, 10 * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, fade * opacity);
    ImGui::SetNextWindowSize({244 * scale, 119 * scale});
    if (ImGui::BeginPopup("##binding", ImGuiWindowFlags_NoMove)) {
        if (!Read(state.visible)) {
            Write(state.bindingCapture, 0);
            ImGui::CloseCurrentPopup();
        }
        auto& binding = ModuleBinding(state, module);
        ImVec2 origin = ImGui::GetWindowPos();
        auto at = [&](float x, float y) {
            return ImVec2{origin.x + x * scale, origin.y + y * scale};
        };
        auto* draw = ImGui::GetWindowDrawList();
        int start = draw->VtxBuffer.Size;
        draw->AddText(at(12, 10), TextColor(), "Назначение");
        bool hold = Read(binding.mode) == 1;
        if (CompactButton("##toggle", "Переключение", at(10, 35), {110 * scale, 27 * scale},
                          !hold)) {
            Write(binding.mode, 0);
            InterlockedIncrement(&state.configRevision);
        }
        if (CompactButton("##hold", "Удержание", at(126, 35), {108 * scale, 27 * scale}, hold)) {
            Write(binding.mode, 1);
            InterlockedIncrement(&state.configRevision);
        }
        bool waiting = Read(state.bindingCapture) == LONG(unsigned(module) + 1);
        std::string key = waiting ? "Нажмите кнопку" : KeyName(Read(binding.key));
        if (CompactButton("##key", key.c_str(), at(10, 70), {224 * scale, 27 * scale}))
            Write(state.bindingCapture, LONG(unsigned(module) + 1));
        ImGui::PushFont(ImGui::GetIO().FontDefault, 11.f);
        draw->AddText(at(12, 102), TextColor(.5f), "Esc — сбросить кнопку");
        ImGui::PopFont();
        FadeVertices(draw, start, fade * opacity);
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}
void ModuleRow(SharedState& state, MenuAnimation& animation, ModuleId module, const char* label,
               const char* description, float y, float scale, ImVec2 origin, float opacity,
               bool available = true) {
    auto at = [&](float x, float top) {
        return ImVec2{origin.x + x * scale, origin.y + top * scale};
    };
    ImGui::PushID(int(module));
    auto& enabled = ModuleValue(state, module);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddText(at(104, y + 6), TextColor(available ? 1.f : .45f), label);
    float labelWidth = HasModuleSettings(module) ? 102.f : 137.f;
    bool clicked = Hit("##label", at(104, y), {labelWidth * scale, 27 * scale});
    bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort);
    bool binding = ImGui::IsItemClicked(ImGuiMouseButton_Right);
    LONG key = Read(ModuleBinding(state, module).key);
    if (key) {
        float start = 104 * scale + ImGui::CalcTextSize(label).x + 6 * scale;
        ImGui::PushFont(ImGui::GetIO().FontDefault, 10.f);
        std::string caption = "[" + KeyName(key) + "]";
        if (start + ImGui::CalcTextSize(caption.c_str()).x <
            (HasModuleSettings(module) ? 208 : 242) * scale)
            draw->AddText({origin.x + start, at(0, y + 9).y}, TextColor(.45f), caption.c_str());
        ImGui::PopFont();
    }
    bool compact = false;
    if (IosSwitch("##switch", at(compact ? 252.f : 248.f, y + (compact ? 2.f : 0.f)),
                  scale * (compact ? .82f : 1.f), Read(enabled) != 0,
                  animation.switches[unsigned(module)], available || Read(enabled)) ||
        (clicked && (available || Read(enabled))))
        Write(enabled, Read(enabled) ? 0 : 1);
    hovered |= ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort);
    binding |= ImGui::IsItemClicked(ImGuiMouseButton_Right);
    if (binding) {
        ImGui::GetStateStorage()->SetFloat(ImGui::GetID("##bind-start"), float(ImGui::GetTime()));
        ImGui::OpenPopup("##binding");
    }
    if (HasModuleSettings(module) && SettingsButton("##settings-button", at(212, y + 1), scale))
        OpenModuleSettings(at(212, y + 31));
    if (hovered && !ImGui::IsPopupOpen("##binding") && !ImGui::IsPopupOpen("##settings")) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 9 * scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {10 * scale, 8 * scale});
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, opacity);
        ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(24, 24, 26, 255));
        ImGui::PushFont(ImGui::GetIO().FontDefault, 13.f);
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(220 * scale);
        ImGui::TextUnformatted(description);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        ImGui::PopFont();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(3);
    }
    BindingPopup(state, module, scale, opacity);
    DrawModuleSettings(state, module, scale, opacity);
    ImGui::PopID();
}
}
void DrawMenu(SharedState& state, MenuAnimation& animation, float scale, ImVec2 origin,
              float opacity, bool captureSupported) {
    ImGui::SetNavCursorVisible(false);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));
    auto at = [&](float x, float y) { return ImVec2{origin.x + x * scale, origin.y + y * scale}; };
    ImGui::SetNextWindowPos(origin);
    ImGui::SetNextWindowSize({312 * scale, 250 * scale});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 3 * scale);
    ImGui::Begin("##leon", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                     ImGuiWindowFlags_NoBringToFrontOnFocus);
    auto* draw = ImGui::GetWindowDrawList();
    int first = draw->VtxBuffer.Size;
    draw->AddRectFilled(at(0, 0), at(312, 250), IM_COL32(16, 16, 16, 255), 15 * scale);
    draw->AddRectFilled(at(0, 0), at(93, 250), IM_COL32(19, 19, 19, 255), 15 * scale,
                        ImDrawFlags_RoundCornersLeft);
    LeonLogo(draw, at(46.5f, 36), 52 * scale, .94f);
    const char* categories[]{"AimBot", "Visuals", "Misc", "Client"};
    int tab = std::clamp(int(Read(state.tab)), 0, 3);
    animation.selectedRow = Animate(animation.selectedRow, 70.f + 42.f * tab, 19.f);
    draw->AddRectFilled(at(0, animation.selectedRow), at(93, animation.selectedRow + 42),
                        IM_COL32(35, 35, 35, 255));
    ImGui::BeginDisabled(!Read(state.visible));
    for (int index = 0; index < 4; ++index) {
        float y = 70.f + 42 * index;
        if (Hit(categories[index], at(0, y), {93 * scale, 42 * scale})) {
            tab = index;
            Write(state.tab, index);
        }
        ImVec2 text = ImGui::CalcTextSize(categories[index]);
        draw->AddText(
            {std::round(at(46.5f, 0).x - text.x * .5f), std::round(at(0, y + 21).y - text.y * .5f)},
            TextColor(index == tab ? 1.f : .86f), categories[index]);
    }
    FadeVertices(draw, first, opacity);
    if (tab != animation.previousTab) {
        animation.content = 0;
        animation.previousTab = tab;
    }
    animation.content = Animate(animation.content, 1.f, 24.f);
    float offset = (1.f - animation.content) * 5;
    ImGui::SetCursorPos({93 * scale, 0});
    ImGui::BeginChild(("##page" + std::to_string(tab)).c_str(), {219 * scale, 250 * scale},
                      ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
                          ImGuiWindowFlags_NoScrollbar);
    ImVec2 pageOrigin{origin.x, origin.y - ImGui::GetScrollY()};
    auto row = [&](ModuleId module, const char* name, const char* description, float y,
                   bool supported = true) {
        ModuleRow(state, animation, module, name, description, y + offset, scale, pageOrigin,
                  opacity, supported);
    };
    auto* body = ImGui::GetWindowDrawList();
    int bodyStart = body->VtxBuffer.Size;
    bool bridge = Read(state.bridgeReady) == 1;
    if (tab == 0) {
        row(ModuleId::HitBox, "HitBox", "Увеличивает область попадания по игрокам.", 25, bridge);
        row(ModuleId::AimAssist, "AimAssist", "Помогает удерживать прицел на цели.", 67,
            Read(state.aimReady) == 1);
        row(ModuleId::TriggerBot, "TriggerBot", "Атакует противника под прицелом.", 109,
            Read(state.triggerReady) == 1);
    }
    if (tab == 0) {
        row(ModuleId::Backtrack, "Backtrack", "Задерживает движения выбранной цели.", 151, bridge);
        row(ModuleId::ShieldBreak, "ShieldBreak", "Подбирает топор против щита.", 193, bridge);
    }
    if (tab == 1) {
        row(ModuleId::Esp, "ESP", "Показывает игроков за стенами.", 25);
        row(ModuleId::NameTags, "NameTags", "Показывает имена, здоровье и экипировку.", 67, bridge);
        row(ModuleId::Hud, "Hud", "Ватермарка, активные бинды и список модулей.", 109);
        row(ModuleId::AspectRatio, "AspectRatio", "Изменяет пропорции игрового изображения.", 151,
            bridge);
        row(ModuleId::FreeCam, "FreeCam", "Свободная камера для осмотра и снимков.", 193, bridge);
        row(ModuleId::HitColor, "HitColor", "Меняет цвет вспышки при получении урона.", 235,
            bridge);
        ImGui::SetCursorPos({0, 291 * scale});
        ImGui::Dummy({1, 1});
    }
    if (tab == 2) {
        row(ModuleId::NoDelay, "NoDelay", "Позволяет быстрее использовать предметы.", 25,
            Read(state.noDelayReady) == 1);
        row(ModuleId::NoSlow, "NoSlow", "Убирает замедление при использовании предметов.", 67,
            bridge);
        row(ModuleId::Boat, "BoatAbuse", "Ускоряет движение с помощью лодок.", 109, bridge);
        row(ModuleId::AutoSwap, "AutoSwap", "Меняет предметы во второй руке по кнопке.", 151,
            bridge);
        row(ModuleId::AutoTotem, "AutoTotem", "Берёт тотем при опасности.", 193, bridge);
        row(ModuleId::Mcf, "MCF", "Добавляет игрока в друзья по кнопке.", 235, bridge);
        row(ModuleId::ClickPearl, "ClickPearl", "Бросает эндер-жемчуг по кнопке.", 277, bridge);
        row(ModuleId::ElytraSwap, "ElytraSwap", "Меняет элитры и запускает фейерверк.", 319,
            bridge);
        row(ModuleId::ElytraRecast, "ElytraRecast", "Возобновляет полёт на элитрах.", 361, bridge);
        row(ModuleId::NoInteract, "NoInteract", "Отключает взаимодействия и выбор сущностей.", 403,
            bridge);
        row(ModuleId::FakeLag, "FakeLag", "Отправляет движения с выбранной задержкой.", 445,
            bridge);
        row(ModuleId::NoFriendDamage, "NoFriendDamage", "Убирает друзей из наведения и атак.", 487,
            bridge);
        row(ModuleId::Binds, "Binds", "Использует выбранные предметы по кнопке.", 529, bridge);
        row(ModuleId::InventoryMove, "InventoryMove", "Позволяет двигаться с открытым инвентарём.",
            571, bridge);
        row(ModuleId::GhostHand, "GhostHand", "Открывает выбранные контейнеры за блоками.", 613,
            bridge);
        row(ModuleId::FixHP, "FixHP", "Берёт здоровье из серверного счётчика.", 655, bridge);
        row(ModuleId::AutoSprint, "AutoSprint", "Автоматически спринтит при движении вперёд.", 697, bridge);
        ImGui::SetCursorPos({0, 711 * scale});
        ImGui::Dummy({1, 1});
    }
    if (tab == 3) {
        auto point = [&](float x, float y) {
            return ImVec2{pageOrigin.x + x * scale, pageOrigin.y + y * scale};
        };
        body->AddText(point(104, 31 + offset), TextColor(), "Выгрузить мод");
        if (CompactButton("##unload", "", point(248, 25 + offset), {48 * scale, 27 * scale}))
            Write(state.unload, 1);
        DrawPowerIcon(body, point(272, 38.5f + offset), 17 * scale, TextColor());
        row(ModuleId::Capture, "OBS bypass",
            Read(state.captureBackend) == 1
                ? "Доступно скрытие только при захвате игры в OBS."
                : "Скрывает визуалы в поддерживаемых записях и скриншотах.",
            65, captureSupported);
        auto sizeSetting = [&](const char* label, const char* id, volatile LONG& setting, float y) {
            body->AddText(point(104, y + 5), TextColor(), label);
            char number[16]{};
            sprintf_s(number, "%ld%%", Read(setting));
            float valueWidth = ImGui::CalcTextSize(number).x / scale;
            body->AddText(point(296 - valueWidth, y + 5), TextColor(.65f), number);
            float value = float(Read(setting));
            if (IosSlider(id, point(187, y + 2.88f), (101 - valueWidth) * scale, scale * .76f,
                          value, 75, 175, 1))
                Write(setting, LONG(std::lround(value)));
        };
        sizeSetting("Размер GUI", "##scale", state.guiScale, 103);
        sizeSetting("Размер HUD", "##hud-scale", state.features.hudScale, 135);
        body->AddText(point(104, 169), TextColor(), "Конфигурация");
        if (CompactButton("##copy", "Копировать", point(104, 187), {92 * scale, 26 * scale}))
            Notify(state, CopySettings(nullptr, state) ? "Конфигурация скопирована"
                                                       : "Буфер обмена занят");
        if (CompactButton("##load", "Загрузить", point(204, 187), {92 * scale, 26 * scale})) {
            std::string error;
            Notify(state, PasteSettings(nullptr, state, error) ? "Конфигурация загружена" : error);
        }
        ImGui::PushID(int(ModuleId::Mcf));
        if (CompactButton("##friends", "Друзья", point(104, 219), {192 * scale, 26 * scale}))
            OpenModuleSettings(point(104, 249));
        DrawModuleSettings(state, ModuleId::Mcf, scale, opacity);
        ImGui::PopID();
    }
    FadeVertices(body, bodyStart, opacity * animation.content);
    ImGui::EndChild();
    ImGui::EndDisabled();
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor();
}
}
