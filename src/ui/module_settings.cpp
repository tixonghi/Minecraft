#include "module_settings.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <sstream>

namespace leon {
namespace {
struct PanelState {
    double opened = 0;
    ImVec2 anchor{};
    ImVec2 grab{};
    float contentHeight = 200;
    float height = 0;
    char search[128]{};
    char friendName[64]{};
    ImGuiID selection = 0;
};
std::map<ImGuiID, PanelState> panels;
std::vector<std::pair<std::string, std::string>> catalog;

const char* SettingsName(ModuleId module) {
    switch (module) {
    case ModuleId::Esp:
        return "ESP";
    case ModuleId::NameTags:
        return "NameTags";
    case ModuleId::AimAssist:
        return "AimAssist";
    case ModuleId::TriggerBot:
        return "TriggerBot";
    case ModuleId::Hud:
        return "Hud";
    case ModuleId::ElytraSwap:
        return "ElytraSwap";
    case ModuleId::Boat:
        return "BoatAbuse";
    case ModuleId::AutoSwap:
        return "AutoSwap";
    case ModuleId::AutoTotem:
        return "AutoTotem";
    case ModuleId::HitBox:
        return "HitBox";
    case ModuleId::Mcf:
        return "Друзья";
    case ModuleId::ClickPearl:
        return "ClickPearl";
    default:
        return ModuleName(module);
    }
}
std::vector<std::string> Friends(const SharedState& state) {
    std::vector<std::string> names;
    std::istringstream input(state.friends);
    std::string name;
    while (std::getline(input, name))
        if (!name.empty())
            names.push_back(name);
    return names;
}
void SaveFriends(SharedState& state, const std::vector<std::string>& names) {
    std::string text;
    for (const auto& name : names) {
        if (!text.empty())
            text += '\n';
        text += name;
    }
    if (text.size() >= sizeof(state.friends)) {
        Notify(state, "Список друзей заполнен");
        return;
    }
    strcpy_s(state.friends, text.c_str());
}
class Panel {
  public:
    Panel(SharedState& state, PanelState& animation, float scale, bool measuring = false,
          float width = 284, float labelWidth = 0)
        : state_(state), animation_(animation), scale_(scale), origin_(ImGui::GetWindowPos()),
          measuring_(measuring), width_(width), labelWidth_(labelWidth) {}
    float Width() const {
        return minimumWidth_;
    }
    float LabelWidth() const {
        return labelWidth_;
    }
    float Height() const {
        return cursor_;
    }
    ImVec2 At(float x, float y) const {
        return {origin_.x + x * scale_, origin_.y + (y - ImGui::GetScrollY() / scale_) * scale_};
    }
    void Label(const char* name, float y, float x = 12,
               ImU32 color = IM_COL32(236, 236, 240, 255)) {
        float baseline = (24 * scale_ - ImGui::GetFontSize()) * .5f;
        ImVec2 point = At(x, y);
        ImGui::GetWindowDrawList()->AddText({point.x, point.y + baseline}, color, name);
    }
    void Toggle(const char* name, volatile LONG& value) {
        if (Measure(name, 32))
            return;
        ImGui::PushID(name);
        ToggleAt(name, value, cursor_);
        cursor_ += 26;
        ImGui::PopID();
    }
    void Color(const char* name, volatile LONG& value) {
        if (Measure(name, 104, 248))
            return;
        ImGui::PushID(name);
        Label(name, cursor_);
        ImGuiID id = ImGui::GetID("##color");
        unsigned color = unsigned(Read(value));
        char caption[16]{};
        sprintf_s(caption, "#%06X", color);
        bool expanded = animation_.selection == id;
        if (CompactButton("##color-choice", caption, At(Right() - 104, cursor_),
                          {104 * scale_, 24 * scale_}, expanded))
            animation_.selection = expanded ? 0 : id;
        cursor_ += 28;
        if (animation_.selection == id) {
            float rgb[]{float((color >> 16) & 255) / 255, float((color >> 8) & 255) / 255,
                        float(color & 255) / 255};
            ImGui::SetCursorScreenPos(At(12, cursor_));
            ImGui::PushItemWidth((width_ - 24) * scale_);
            if (ImGui::ColorPicker3(
                    "##picker", rgb,
                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoSidePreview |
                        ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_PickerHueBar))
                Write(value, (LONG(std::lround(rgb[0] * 255)) << 16) |
                                 (LONG(std::lround(rgb[1] * 255)) << 8) |
                                 LONG(std::lround(rgb[2] * 255)));
            cursor_ += ImGui::GetItemRectSize().y / scale_ + 8;
            ImGui::PopItemWidth();
        }
        ImGui::PopID();
    }
    void Slider(const char* name, volatile LONG& value, LONG minimum, LONG maximum,
                float divisor = 1, int precision = 0, LONG step = 1,
                volatile LONG* enabled = nullptr) {
        if (Measure(name, enabled ? 144.f : 120.f))
            return;
        ImGui::PushID(name);
        Label(name, cursor_);
        char number[32]{};
        sprintf_s(number, "%.*f", precision, Read(value) / divisor);
        float right = enabled ? Right() - 44 : Right();
        float textWidth = ImGui::CalcTextSize(number).x / scale_;
        Label(number, cursor_, right - textWidth, IM_COL32(154, 154, 161, 255));
        if (enabled)
            Switch(*enabled, cursor_, Right() - 32);
        if (!enabled || Read(*enabled)) {
            float current = Read(value) / divisor;
            float left = Right() - (enabled ? 144.f : 120.f);
            float width = right - textWidth - 8 - left;
            if (IosSlider("##slider", At(left, cursor_ + 2.88f), width * scale_, scale_ * .76f,
                          current, minimum / divisor, maximum / divisor, step / divisor))
                Write(value, LONG(std::lround(current * divisor)));
        }
        cursor_ += 28;
        ImGui::PopID();
    }
    void Range(const char* name, volatile LONG& minimum, volatile LONG& maximum, float low = 0,
               float high = 720) {
        if (Measure(name, 156))
            return;
        ImGui::PushID(name);
        Label(name, cursor_);
        char number[40]{};
        sprintf_s(number, "%ld–%ld", Read(minimum), Read(maximum));
        float textWidth = ImGui::CalcTextSize(number).x / scale_;
        Label(number, cursor_, Right() - textWidth, IM_COL32(154, 154, 161, 255));
        float lower = float(Read(minimum)), upper = float(Read(maximum));
        float left = Right() - 156.f;
        if (IosRangeSlider("##range", At(left, cursor_ + 2.88f),
                           (Right() - textWidth - 8 - left) * scale_, scale_ * .76f, lower, upper,
                           low, high, 1)) {
            Write(minimum, LONG(std::lround(lower)));
            Write(maximum, LONG(std::lround(upper)));
        }
        cursor_ += 28;
        ImGui::PopID();
    }
    void Choice(const char* name, volatile LONG& selected, const char* const* choices,
                unsigned count) {
        float choiceWidth = 0;
        for (unsigned index = 0; index < count; ++index)
            choiceWidth =
                std::max(choiceWidth, ImGui::CalcTextSize(choices[index]).x / scale_ + 16);
        if (Measure(name, choiceWidth, choiceWidth * 2 + 32))
            return;
        ImGui::PushID(name);
        Label(name, cursor_);
        ImGuiID id = ImGui::GetID("##selection");
        LONG value = std::clamp(Read(selected), 0L, LONG(count - 1));
        bool expanded = animation_.selection == id;
        if (CompactButton("##choice", choices[value], At(Right() - choiceWidth, cursor_),
                          {choiceWidth * scale_, 24 * scale_}, expanded))
            animation_.selection = expanded ? 0 : id;
        cursor_ += 28;
        auto* storage = ImGui::GetStateStorage();
        float expansion =
            Animate(storage->GetFloat(id), animation_.selection == id ? 1.f : 0.f, 24.f);
        storage->SetFloat(id, expansion);
        if (expansion > .001f) {
            auto* draw = ImGui::GetWindowDrawList();
            unsigned rows = (count + 1) / 2;
            ImVec2 origin = At(12, cursor_);
            float height = (rows * 25 + 12) * expansion;
            ImGui::PushClipRect(origin, At(Right(), cursor_ + height), true);
            int first = draw->VtxBuffer.Size;
            draw->AddRectFilled(origin, At(Right(), cursor_ + height - 4 * expansion),
                                IM_COL32(28, 28, 31, 255), 8 * scale_);
            for (unsigned index = 0; index < count; ++index) {
                ImGui::PushID(int(index));
                if (CompactButton("##option", choices[index],
                                  At(16.f + float(index % 2) * (width_ - 28) * .5f,
                                     cursor_ + 4 + float(index / 2) * 25),
                                  {(width_ - 36) * .5f * scale_, 23 * scale_},
                                  value == LONG(index))) {
                    Write(selected, index);
                    animation_.selection = 0;
                }
                ImGui::PopID();
            }
            FadeVertices(draw, first, expansion);
            ImGui::PopClipRect();
            cursor_ += height;
        }
        ImGui::PopID();
    }
    void Mask(const char* name, volatile LONG& selected, const char* const* choices,
              unsigned count) {
        if (Measure(name, 104))
            return;
        ImGui::PushID(name);
        Label(name, cursor_);
        unsigned mask = unsigned(Read(selected));
        unsigned enabled = 0;
        for (unsigned index = 0; index < count; ++index)
            enabled += (mask >> index) & 1;
        std::string caption = enabled ? "Выбрано: " + std::to_string(enabled) : "Не выбрано";
        ImGuiID id = ImGui::GetID("##mask");
        bool expanded = animation_.selection == id;
        if (CompactButton("##select", caption.c_str(), At(Right() - 104, cursor_),
                          {104 * scale_, 24 * scale_}, expanded))
            animation_.selection = expanded ? 0 : id;
        cursor_ += 28;
        auto* storage = ImGui::GetStateStorage();
        float expansion =
            Animate(storage->GetFloat(id), animation_.selection == id ? 1.f : 0.f, 24);
        storage->SetFloat(id, expansion);
        if (expansion > .001f) {
            auto* draw = ImGui::GetWindowDrawList();
            float height = (count * 26.f + 6) * expansion;
            ImGui::PushClipRect(At(8, cursor_), At(Right() + 4, cursor_ + height), true);
            int first = draw->VtxBuffer.Size;
            draw->AddRectFilled(At(8, cursor_), At(Right() + 4, cursor_ + height - 2 * expansion),
                                IM_COL32(28, 28, 31, 255), 8 * scale_);
            for (unsigned index = 0; index < count; ++index) {
                ImGui::PushID(int(index));
                LONG value = (mask >> index) & 1;
                ToggleAt(choices[index], value, cursor_ + 2 + index * 26);
                if (value != LONG((mask >> index) & 1)) {
                    mask ^= 1 << index;
                    Write(selected, mask);
                }
                ImGui::PopID();
            }
            FadeVertices(draw, first, expansion);
            ImGui::PopClipRect();
            cursor_ += height;
        }
        ImGui::PopID();
    }
    void Bind(const char* label, unsigned index) {
        bool waiting = Read(state_.bindingCapture) == LONG(unsigned(ModuleId::Count) + index + 1);
        std::string text = waiting ? "Нажмите кнопку" : KeyName(Read(ActionBinding(state_, index)));
        if (Measure(label, std::max(64.f, ImGui::CalcTextSize(text.c_str()).x / scale_ + 20)))
            return;
        ImGui::PushID(label);
        Label(label, cursor_);
        float width = std::max(64.f, ImGui::CalcTextSize(text.c_str()).x / scale_ + 20);
        float left = Right() - width;
        if (CompactButton("##key", text.c_str(), At(left, cursor_), {width * scale_, 24 * scale_}))
            Write(state_.bindingCapture, LONG(unsigned(ModuleId::Count) + index + 1));
        cursor_ += 28;
        ImGui::PopID();
    }
    void ItemBindings() {
        if (Measure("", 0, 284))
            return;
        bool any = false;
        unsigned empty = 10;
        for (unsigned index = 0; index < 10; ++index) {
            auto& binding = state_.itemBindings[index];
            if (!binding.item[0]) {
                empty = std::min(empty, index);
                continue;
            }
            any = true;
            ImGui::PushID(int(index));
            auto found = std::find_if(catalog.begin(), catalog.end(),
                                      [&](const auto& item) { return item.first == binding.item; });
            std::string label = found == catalog.end() ? binding.item : found->second;
            bool waiting = Read(state_.bindingCapture) == LONG(1001 + index);
            std::string key = waiting ? "..." : KeyName(Read(binding.key));
            ImGui::PushClipRect(At(12, cursor_), At(Right() - 115, cursor_ + 26), true);
            Label(label.c_str(), cursor_);
            ImGui::PopClipRect();
            if (CompactButton("##bind", key.c_str(), At(Right() - 108, cursor_),
                              {78 * scale_, 24 * scale_}))
                Write(state_.bindingCapture, LONG(1001 + index));
            if (CompactButton("##remove", "", At(Right() - 24, cursor_),
                              {24 * scale_, 24 * scale_})) {
                binding.item[0] = 0;
                Write(binding.key, 0);
                Write(state_.bindingCapture, 0);
                InterlockedIncrement(&state_.configRevision);
            }
            DrawCloseIcon(ImGui::GetWindowDrawList(), At(Right() - 12, cursor_ + 12), 9 * scale_,
                          IM_COL32(210, 210, 215, 255));
            cursor_ += 28;
            ImGui::PopID();
        }
        if (empty < 10) {
            if (CompactButton("##add-item-bind", "+", At(12, cursor_),
                              {(width_ - 24) * scale_, 25 * scale_}))
                Write(state_.itemBindRequest, LONG(empty + 1));
            cursor_ += 30;
        }
        if (any) {
            Toggle("Обход свапов", state_.features.bindsBypass);
            Toggle("Легитно", state_.features.bindsLegit);
        }
    }
    void Item(unsigned index) {
        if (Measure("", 0, 224))
            return;
        ImGui::PushID(int(index));
        std::string selected = state_.customItems[index];
        auto found = std::find_if(catalog.begin(), catalog.end(),
                                  [&](const auto& item) { return item.first == selected; });
        std::string label = found == catalog.end() ? "Выбрать предмет" : found->second;
        if (CompactButton("##item", label.c_str(), At(12, cursor_),
                          {(width_ - 24) * scale_, 25 * scale_})) {
            animation_.search[0] = 0;
            ImGui::OpenPopup("##items");
        }
        ImGui::SetNextWindowSize({284 * scale_, 270 * scale_});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {8 * scale_, 8 * scale_});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8 * scale_, 5 * scale_});
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6 * scale_);
        if (ImGui::BeginPopup("##items")) {
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##search", "Найти предмет", animation_.search,
                                     sizeof(animation_.search));
            ImGui::BeginChild("##catalog", {0, 220 * scale_}, ImGuiChildFlags_None,
                              ImGuiWindowFlags_NoScrollbar);
            for (const auto& [id, name] : catalog) {
                if (animation_.search[0] && name.find(animation_.search) == std::string::npos &&
                    id.find(animation_.search) == std::string::npos)
                    continue;
                if (ImGui::Selectable((name + "##" + id).c_str(), id == selected)) {
                    strncpy_s(state_.customItems[index], id.c_str(), _TRUNCATE);
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndChild();
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar(3);
        cursor_ += 31;
        ImGui::PopID();
    }
    void Threats() {
        if (Measure("Брать при", 108))
            return;
        const char* names[]{"Падение", "Опасный обсидиан", "Кристалл",    "Булава",  "Овцы",
                            "Элитры",  "Вагонетка с ТНТ",  "Горящий ТНТ", "Трезубец"};
        Label("Брать при", cursor_);
        unsigned mask = unsigned(Read(state_.features.totemThreats));
        unsigned count = 0;
        for (unsigned value = mask; value; value >>= 1)
            count += value & 1;
        std::string text = "Выбрано: " + std::to_string(count);
        if (CompactButton("##threats", text.c_str(), At(Right() - 108, cursor_),
                          {108 * scale_, 24 * scale_}))
            ImGui::OpenPopup("##threat-list");
        float threatLabelWidth = 0;
        for (const char* name : names)
            threatLabelWidth = std::max(threatLabelWidth, ImGui::CalcTextSize(name).x / scale_);
        ImGui::SetNextWindowSize({(threatLabelWidth + 68) * scale_, 254 * scale_});
        if (ImGui::BeginPopup("##threat-list", ImGuiWindowFlags_NoScrollbar)) {
            ImVec2 savedOrigin = origin_;
            float savedLabelWidth = labelWidth_;
            float savedWidth = width_;
            origin_ = ImGui::GetWindowPos();
            labelWidth_ = threatLabelWidth;
            width_ = ImGui::GetWindowSize().x / scale_;
            for (unsigned index = 0; index < 9; ++index) {
                ImGui::PushID(int(index));
                LONG value = (mask >> index) & 1;
                ToggleAt(names[index], value, 8.f + 26 * index);
                if (value != LONG((mask >> index) & 1)) {
                    mask ^= 1 << index;
                    Write(state_.features.totemThreats, mask);
                }
                ImGui::PopID();
            }
            origin_ = savedOrigin;
            labelWidth_ = savedLabelWidth;
            width_ = savedWidth;
            ImGui::EndPopup();
        }
        cursor_ += 30;
    }
    void FriendList() {
        if (Measure("", 0, 224))
            return;
        auto names = Friends(state_);
        cursor_ += 4;
        Label(("Друзья: " + std::to_string(names.size())).c_str(), cursor_);
        cursor_ += 25;
        ImGui::SetCursorScreenPos(At(12, cursor_));
        ImGui::SetNextItemWidth((width_ - 62) * scale_);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                            {8 * scale_, (24 * scale_ - ImGui::GetFontSize()) * .5f});
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6 * scale_);
        bool enter = ImGui::InputTextWithHint("##friend-name", "Ник игрока", animation_.friendName,
                                              sizeof(animation_.friendName),
                                              ImGuiInputTextFlags_EnterReturnsTrue);
        ImGui::PopStyleVar(2);
        bool add = CompactButton("##add-friend", "+", At(Right() - 32, cursor_),
                                 {32 * scale_, 24 * scale_});
        if ((enter || add) && animation_.friendName[0]) {
            std::string name(animation_.friendName);
            name.erase(
                std::remove_if(name.begin(), name.end(), [](unsigned char ch) { return ch <= 32; }),
                name.end());
            if (!name.empty() && std::none_of(names.begin(), names.end(), [&](const auto& item) {
                    return _stricmp(item.c_str(), name.c_str()) == 0;
                })) {
                names.push_back(name);
                SaveFriends(state_, names);
            }
            animation_.friendName[0] = 0;
        }
        cursor_ += 31;
        for (unsigned index = 0; index < names.size(); ++index) {
            ImGui::PushID(int(index));
            Label(names[index].c_str(), cursor_);
            if (CompactButton("##remove", "×", At(Right() - 24, cursor_),
                              {24 * scale_, 22 * scale_})) {
                names.erase(names.begin() + index);
                SaveFriends(state_, names);
                ImGui::PopID();
                break;
            }
            cursor_ += 26;
            ImGui::PopID();
        }
    }

  private:
    bool Measure(const char* name, float controlWidth, float minimumWidth = 0) {
        if (!measuring_)
            return false;
        labelWidth_ = std::max(labelWidth_, ImGui::CalcTextSize(name).x / scale_);
        controlWidth_ = std::max(controlWidth_, controlWidth);
        minimumWidth_ = std::max({minimumWidth_, minimumWidth,
                                  ImGui::CalcTextSize(name).x / scale_ + controlWidth + 36});
        return true;
    }
    float ControlsLeft() const {
        return 24 + labelWidth_;
    }
    float Right() const {
        return width_ - 12;
    }
    void Switch(volatile LONG& value, float y, float left = -1) {
        auto* storage = ImGui::GetStateStorage();
        ImGuiID id = ImGui::GetID("##switch-animation");
        float progress = storage->GetFloat(id, Read(value) ? 1.f : 0.f);
        if (IosSwitch("##switch", At(left < 0 ? Right() - 32 : left, y + 3), scale_ * (2.f / 3.f),
                      Read(value) != 0, progress))
            Write(value, Read(value) ? 0 : 1);
        storage->SetFloat(id, progress);
    }
    void ToggleAt(const char* name, volatile LONG& value, float y) {
        Label(name, y);
        ImGui::SetCursorScreenPos(At(12, y));
        if (ImGui::InvisibleButton("##label", {(Right() - 52) * scale_, 22 * scale_}))
            Write(value, Read(value) ? 0 : 1);
        Switch(value, y);
    }
    SharedState& state_;
    PanelState& animation_;
    float scale_;
    ImVec2 origin_;
    float cursor_ = 4;
    bool measuring_ = false;
    float width_ = 284;
    float labelWidth_ = 0;
    float controlWidth_ = 0;
    float minimumWidth_ = 120;
};
void Contents(Panel& panel, SharedState& state, ModuleId module) {
    auto& value = state.features;
    switch (module) {
    case ModuleId::Esp: {
        const char* projection[]{"2D", "3D"};
        const char* styles[]{"Full", "Corner"};
        panel.Choice("Проекция", value.espProjection, projection, 2);
        panel.Choice("Рамка", value.espStyle, styles, 2);
        panel.Toggle("На предметы", value.espItems);
        break;
    }
    case ModuleId::HitColor:
        panel.Color("Цвет", value.hitColorRgb);
        panel.Slider("Непрозрачность", value.hitColorAlpha, 0, 1000, 1000, 2, 10);
        break;
    case ModuleId::TriggerBot: {
        const char* versions[]{"1.12+", "1.8.x"};
        const char* random[]{"Обычная", "Гаусс", "Живая"};
        const char* criticals[]{"Умные", "Только криты", "Обычные"};
        panel.Choice("Версия PvP", value.triggerVersion, versions, 2);
        panel.Slider("Дальность", value.triggerReach, 5, 60, 10, 1);
        if (Read(value.triggerVersion) == 1) {
            panel.Range("КПС", value.triggerCpsMinimum, value.triggerCpsMaximum, 1, 20);
            panel.Choice("Ритм", value.triggerRandom, random, 3);
        } else {
            panel.Choice("Удары", value.triggerCriticals, criticals, 3);
            panel.Toggle("Сброс спринта", value.triggerSprint);
            panel.Toggle("Рандомизация ударов", value.triggerRandomHits);
            if (Read(value.triggerRandomHits)) {
                panel.Range("Воздух, мс", value.hitAirMinimum, value.hitAirMaximum, 0, 1000);
                panel.Slider("Ранний удар до, мс", value.hitEarly, 0, 1000);
                panel.Slider("Заряд от, %", value.hitGroundMinimum, 0, Read(value.hitGroundMaximum),
                             10, 1);
                panel.Slider("Заряд до, %", value.hitGroundMaximum, Read(value.hitGroundMinimum),
                             1000, 10, 1);
            }
        }
        panel.Toggle("Через стены", value.triggerWalls);
        if (!Read(value.triggerWalls))
            panel.Toggle("Бить через двери", value.triggerDoors);
        panel.Toggle("Через игроков", value.triggerPlayers);
        panel.Toggle("Не мешать предмету", value.triggerUsing);
        panel.Toggle("Фильтры AimAssist", value.triggerAimFilters);
        break;
    }
    case ModuleId::InventoryMove: {
        const char* modes[]{"Vanilla", "Grim"};
        panel.Choice("Режим", value.inventoryMode, modes, 2);
        if (Read(value.inventoryMode))
            panel.Slider("Задержка клика, мс", value.inventoryDelay, 0, 500);
        panel.Slider("Задержка отпускания, мс", value.inventoryFlush, 0, 500);
        panel.Toggle("Красться", value.inventorySneak);
        panel.Toggle("Инвентарь в портале", value.inventoryPortal);
        panel.Toggle("Поворот стрелками", value.inventoryRotate);
        if (Read(value.inventoryRotate))
            panel.Slider("Скорость поворота", value.inventoryRotateSpeed, 1, 100, 10, 1);
        break;
    }
    case ModuleId::GhostHand: {
        const char* containers[]{"Сундуки", "Эндер-сундуки", "Бочки",     "Шалкеры",
                                 "Воронки", "Печи",          "Раздатчики"};
        panel.Slider("Дистанция", value.ghostRange, 10, 100, 10, 1);
        panel.Slider("FOV", value.ghostFov, 5, 90);
        panel.Mask("Контейнеры", value.ghostContainers, containers, 7);
        break;
    }
    case ModuleId::AspectRatio:
        panel.Slider("Соотношение", value.aspectValue, 50, 350, 100, 2);
        panel.Toggle("Не трогать руки", value.aspectHands);
        break;
    case ModuleId::FreeCam:
        panel.Slider("Скорость", value.freeSpeed, 1, 30);
        panel.Toggle("Замораживать игрока", value.freeFreeze);
        break;
    case ModuleId::FixHP:
        panel.Toggle("Учитывать поглощение", value.fixAbsorption);
        break;
    case ModuleId::NoInteract:
        panel.Toggle("Игнор интеракта", value.ignoreInteract);
        panel.Toggle("Игнор ентити", value.ignoreEntity);
        break;
    case ModuleId::Backtrack:
        panel.Slider("Задержка, мс", value.backtrackDelay, 50, 500, 1, 0, 10);
        panel.Toggle("Рамки", value.backtrackRender);
        break;
    case ModuleId::FakeLag:
        panel.Slider("Задержка, мс", value.fakeLagDelay, 0, 1000, 1, 0, 10);
        panel.Toggle("Рамка", value.fakeLagRender);
        panel.Toggle("Сброс при откидывании", value.fakeLagKnockback);
        break;
    case ModuleId::ShieldBreak:
        panel.Slider("Дистанция", value.shieldReach, 10, 60, 10, 1);
        panel.Toggle("Автоатака", value.shieldAttack);
        break;
    case ModuleId::Binds:
        panel.ItemBindings();
        break;
    case ModuleId::Hud:
        panel.Toggle("WaterMark", value.hudWatermark);
        panel.Toggle("Keybinds", value.hudKeybinds);
        panel.Toggle("ArrayList", value.hudArrayList);
        panel.Toggle("Notifications", value.hudNotifications);
        break;
    case ModuleId::Boat: {
        const char* modes[]{"При выходе", "Столкновение"};
        panel.Choice("Режим", state.boatMode, modes, 2);
        panel.Slider("Скорость XZ", state.boatHorizontalSpeed, 10, 1000, 100, 1, 10,
                     &state.boatHorizontal);
        panel.Slider("Скорость Y", state.boatVerticalSpeed, 10, 500, 100, 1, 10,
                     &state.boatVertical);
        panel.Slider("Хитбокс лодки", value.boatBox, 0, 300, 100, 2);
        break;
    }
    case ModuleId::HitBox:
        panel.Slider("Размер XZ", value.hitBoxXZ, 0, 200, 100, 2);
        panel.Slider("Размер Y", value.hitBoxY, 0, 200, 100, 2);
        panel.Toggle("Рамки F3+B", value.hitBoxVisible);
        break;
    case ModuleId::AimAssist: {
        const char* modes[]{"Нейро", "Мышка", "Инерция", "Обычный"};
        const char* targets[]{"Игроки", "Животные", "Мобы"};
        const char* ignored[]{"Невидимых", "Друзей"};
        const char* points[]{"Мульти", "Без", "Центр"};
        panel.Slider("FOV", value.aimFov, 0, 360);
        panel.Toggle("Круг FOV", value.aimCircle);
        panel.Choice("Тип аима", value.aimMode, modes, 4);
        if (Read(value.aimMode) == 1)
            panel.Slider("Эффективность", value.aimStrength, 0, 100);
        if (Read(value.aimMode) == 2) {
            panel.Range("Скорость Yaw", value.aimYawMinimum, value.aimYawMaximum);
            panel.Range("Скорость Pitch", value.aimPitchMinimum, value.aimPitchMaximum);
        }
        if (Read(value.aimMode) == 3) {
            panel.Range("Скорость Yaw", value.aimNormalYawMinimum, value.aimNormalYawMaximum);
            panel.Range("Скорость Pitch", value.aimNormalPitchMinimum, value.aimNormalPitchMaximum);
            panel.Slider("Плавность", value.aimNormalSmooth, 0, 100);
            panel.Slider("Кривизна", value.aimNormalCurve, 0, 100);
        }
        panel.Mask("Цели", value.aimTargets, targets, 3);
        panel.Mask("Игнорировать", value.aimIgnore, ignored, 2);
        panel.Choice("Поинт", value.aimPoint, points, 3);
        panel.Slider("Дистанция", value.aimDistance, 0, 100, 10, 1);
        panel.Toggle("Через стены", value.aimWalls);
        break;
    }
    case ModuleId::NameTags:
        panel.Toggle("На предметы", value.nameItems);
        panel.Toggle("Экипировка", value.nameEquipment);
        if (Read(value.nameEquipment))
            panel.Toggle("Зачарования", value.nameEnchantments);
        break;
    case ModuleId::ElytraSwap:
        panel.Bind("Смена элитры", 4);
        panel.Bind("Фейерверк", 5);
        panel.Toggle("Легитный пуск", value.fireworkLegit);
        panel.Slider("Задержка", value.elytraDelay, 0, 150, 1, 0, 5);
        break;
    case ModuleId::AutoSwap: {
        const char* items[]{"Тотем", "Талисман", "Щит",   "Шар",
                            "Гепл",  "Чарка",    "Палка", "Свой предмет"};
        panel.Choice("Первый предмет", value.swapFirst, items, 8);
        if (Read(value.swapFirst) == 7)
            panel.Item(0);
        panel.Choice("Второй предмет", value.swapSecond, items, 8);
        if (Read(value.swapSecond) == 7)
            panel.Item(1);
        panel.Toggle("Третий предмет", value.swapThirdEnabled);
        if (Read(value.swapThirdEnabled)) {
            panel.Choice("Выбор третьего", value.swapThird, items, 8);
            if (Read(value.swapThird) == 7)
                panel.Item(2);
        }
        panel.Bind("Первая кнопка", 0);
        if (Read(value.swapThirdEnabled))
            panel.Bind("Вторая кнопка", 1);
        panel.Toggle("Обход свапов", value.swapBypass);
        if (Read(value.swapBypass))
            panel.Slider("Задержка", value.swapDelay, 0, 1000, 1, 0, 10);

        break;
    }
    case ModuleId::AutoTotem: {
        panel.Toggle("Всегда брать", value.totemAlways);
        if (!Read(value.totemAlways)) {
            panel.Slider("Здоровье", value.totemHealth, 0, 20);
            panel.Threats();
            LONG threats = Read(value.totemThreats);
            if (threats & 32)
                panel.Slider("HP на элитрах", value.totemElytraHealth, 0, 20);
            if (threats & 128)
                panel.Slider("Радиус ТНТ", value.totemTntRadius, 1, 20);
            if (threats & 256)
                panel.Slider("Трезубец, м", value.totemTridentDistance, 5, 50);
            if (threats & 4) {
                panel.Toggle("Не менять шар", value.totemKeepHead);
                if (Read(value.totemKeepHead))
                    panel.Slider("HP с шаром", value.totemHeadHealth, 0, 20);
            }
            panel.Toggle("Золотое здоровье", value.totemGoldenHealth);
            panel.Toggle("Вернуть предмет", value.totemReturn);
        }
        panel.Toggle("Перезарядка", value.totemCooldown);
        panel.Toggle("Обход свапов", value.totemBypass);
        if (Read(value.totemBypass))
            panel.Slider("Задержка", value.totemDelay, 0, 150, 1, 0, 5);
        panel.Toggle("Беречь чары", value.totemSaveEnchanted);
        break;
    }
    case ModuleId::Mcf:
        panel.Bind("Кнопка", 2);
        panel.FriendList();
        break;
    case ModuleId::ClickPearl:
        panel.Bind("Кнопка", 3);
        panel.Slider("Задержка", value.pearlDelay, 0, 300, 1, 0, 5);
        panel.Toggle("Легитный", value.pearlLegit);
        break;
    default:
        break;
    }
}
}
void SetItemCatalog(std::vector<std::pair<std::string, std::string>> entries) {
    catalog = std::move(entries);
}
bool HasModuleSettings(ModuleId module) {
    return module == ModuleId::Esp || module == ModuleId::Boat || module == ModuleId::AutoSwap ||
           module == ModuleId::AutoTotem || module == ModuleId::HitBox || module == ModuleId::Mcf ||
           module == ModuleId::ClickPearl || module == ModuleId::NameTags ||
           module == ModuleId::ElytraSwap || module == ModuleId::AimAssist ||
           module == ModuleId::TriggerBot || module == ModuleId::Hud ||
           module == ModuleId::NoInteract || module == ModuleId::Backtrack ||
           module == ModuleId::FakeLag || module == ModuleId::ShieldBreak ||
           module == ModuleId::Binds || module == ModuleId::InventoryMove ||
           module == ModuleId::GhostHand || module == ModuleId::AspectRatio ||
           module == ModuleId::FreeCam || module == ModuleId::FixHP || module == ModuleId::HitColor;
}
void OpenModuleSettings(ImVec2 anchor) {
    auto& panel = panels[ImGui::GetID("##settings")];
    panel.anchor = anchor;
    panel.opened = ImGui::GetTime();
    panel.height = 0;
    ImGui::OpenPopup("##settings");
}
void DrawModuleSettings(SharedState& state, ModuleId module, float scale, float opacity) {
    if (!HasModuleSettings(module) || !ImGui::IsPopupOpen("##settings"))
        return;
    auto& panel = panels[ImGui::GetID("##settings")];
    float opening = std::clamp(float((ImGui::GetTime() - panel.opened) / .16), 0.f, 1.f);
    float eased = opening * opening * (3.f - 2.f * opening);
    float desired = std::min(320.f, panel.contentHeight + 44);
    panel.height = panel.height == 0 ? desired : Animate(panel.height, desired, 24.f);
    float height = std::min(panel.height * scale, ImGui::GetIO().DisplaySize.y - 24 * scale);
    Panel metrics(state, panel, scale, true);
    Contents(metrics, state, module);
    float logicalWidth =
        std::max(metrics.Width(), ImGui::CalcTextSize(SettingsName(module)).x / scale + 78);
    float width = logicalWidth * scale;
    ImVec2 position{
        std::clamp(panel.anchor.x, 8 * scale,
                   std::max(8 * scale, ImGui::GetIO().DisplaySize.x - width - 8 * scale)),
        std::clamp(panel.anchor.y, 8 * scale,
                   std::max(8 * scale, ImGui::GetIO().DisplaySize.y - height - 8 * scale)) +
            (1.f - eased) * 5 * scale};
    ImGui::SetNextWindowPos(position);
    ImGui::SetNextWindowSize({width, height});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 12 * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 3 * scale);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, eased * opacity);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(20, 20, 22, 255));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(35, 35, 38, 255));
    ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(49, 49, 53, 255));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(56, 56, 60, 255));
    if (ImGui::BeginPopup("##settings", ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoBackground |
                                            ImGuiWindowFlags_NoSavedSettings)) {
        if (!Read(state.visible) ||
            (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) &&
             ImGui::IsKeyPressed(ImGuiKey_Escape)))
            ImGui::CloseCurrentPopup();
        auto* draw = ImGui::GetWindowDrawList();
        int start = draw->VtxBuffer.Size;
        ImVec2 origin = ImGui::GetWindowPos();
        ImGui::SetCursorScreenPos(origin);
        ImGui::InvisibleButton("##drag-header", {width - 44 * scale, 38 * scale});
        if (ImGui::IsItemActivated())
            panel.grab = {ImGui::GetIO().MousePos.x - origin.x,
                          ImGui::GetIO().MousePos.y - origin.y};
        if (ImGui::IsItemActive() && ImGui::IsMouseDown(0)) {
            ImVec2 mouse = ImGui::GetIO().MousePos;
            panel.anchor = {
                std::clamp(mouse.x - panel.grab.x, 8 * scale,
                           std::max(8 * scale, ImGui::GetIO().DisplaySize.x - width - 8 * scale)),
                std::clamp(mouse.y - panel.grab.y, 8 * scale,
                           std::max(8 * scale, ImGui::GetIO().DisplaySize.y - height - 8 * scale))};
            ImGui::SetWindowPos(panel.anchor);
            origin = ImGui::GetWindowPos();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
        draw->AddRectFilled(origin, {origin.x + width, origin.y + height},
                            IM_COL32(20, 20, 22, 255), 12 * scale);
        draw->AddRect(origin, {origin.x + width, origin.y + height}, IM_COL32(58, 58, 63, 255),
                      12 * scale);
        DrawSettingsIcon(draw, {origin.x + 20 * scale, origin.y + 19 * scale}, 17 * scale,
                         IM_COL32(205, 205, 212, 255));
        draw->AddText({origin.x + 36 * scale, origin.y + (38 * scale - ImGui::GetFontSize()) * .5f},
                      IM_COL32(242, 242, 245, 255), SettingsName(module));
        if (CompactButton("##close", "", {origin.x + width - 36 * scale, origin.y + 7 * scale},
                          {24 * scale, 24 * scale}))
            ImGui::CloseCurrentPopup();
        DrawCloseIcon(draw, {origin.x + width - 24 * scale, origin.y + 19 * scale}, 11 * scale,
                      IM_COL32(230, 230, 234, 255));
        FadeVertices(draw, start, eased * opacity);
        ImGui::SetCursorPos({0, 38 * scale});
        ImGui::BeginChild("##settings-body", {width, height - 44 * scale}, ImGuiChildFlags_None,
                          ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
        auto* body = ImGui::GetWindowDrawList();
        int bodyStart = body->VtxBuffer.Size;
        Panel contents(state, panel, scale, false, logicalWidth, metrics.LabelWidth());
        Contents(contents, state, module);
        panel.contentHeight = contents.Height();
        ImGui::SetCursorPos({0, contents.Height() * scale});
        ImGui::Dummy({1, 1});
        FadeVertices(body, bodyStart, eased * opacity);
        ImGui::EndChild();
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(4);
}
}
