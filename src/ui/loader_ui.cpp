#include "loader_ui.hpp"
#include "imgui.h"
#include "injector.hpp"
#include "app_reset.hpp"
#include "resources.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cfloat>

namespace leon {
namespace {
constexpr ImU32 Background = IM_COL32(14, 25, 29, 255);
constexpr ImU32 Border = IM_COL32(49, 61, 65, 255);
constexpr ImU32 Text = IM_COL32(190, 199, 203, 255);
constexpr ImU32 Muted = IM_COL32(128, 142, 148, 255);
constexpr ImU32 Accent = IM_COL32(123, 194, 21, 255);

std::string Utf8(const std::wstring& value) {
    int size = WideCharToMultiByte(CP_UTF8, 0, value.c_str(), int(value.size()), nullptr, 0,
                                   nullptr, nullptr);
    std::string result(size, ' ');
    WideCharToMultiByte(CP_UTF8, 0, value.c_str(), int(value.size()), result.data(), size, nullptr,
                        nullptr);
    return result;
}

bool Hit(const char* id, ImVec2 position, ImVec2 size, bool enabled = true) {
    ImGui::SetCursorScreenPos(position);
    ImGui::BeginDisabled(!enabled);
    bool clicked = ImGui::InvisibleButton(id, size);
    ImGui::EndDisabled();
    return enabled && clicked;
}

bool Button(ImDrawList* draw, const char* label, ImVec2 position, bool enabled, ImFont* font) {
    bool clicked = Hit(label, position, {126, 28}, enabled);
    bool hovered = enabled && ImGui::IsItemHovered();
    int shade = hovered ? 8 : 0;
    draw->AddRectFilledMultiColor(position, {position.x + 126, position.y + 28},
                                  IM_COL32(34 + shade, 46 + shade, 51 + shade, 255),
                                  IM_COL32(34 + shade, 46 + shade, 51 + shade, 255),
                                  IM_COL32(25 + shade, 36 + shade, 41 + shade, 255),
                                  IM_COL32(25 + shade, 36 + shade, 41 + shade, 255));
    draw->AddRect(position, {position.x + 126, position.y + 28}, IM_COL32(5, 12, 15, 255));
    draw->AddRect({position.x + 1, position.y + 1}, {position.x + 125, position.y + 27}, Border);
    ImVec2 size = font->CalcTextSizeA(10.f, FLT_MAX, 0, label);
    draw->AddText(font, 10.f,
                  {std::round(position.x + (126 - size.x) * .5f),
                   std::round(position.y + (28 - size.y) * .5f)},
                  enabled ? Text : Muted, label);
    return clicked;
}

void Group(ImDrawList* draw, const char* title, ImVec2 position, ImVec2 size, ImFont* font) {
    draw->AddRect(position, {position.x + size.x, position.y + size.y}, IM_COL32(4, 11, 14, 255));
    draw->AddRect({position.x + 1, position.y + 1},
                  {position.x + size.x - 1, position.y + size.y - 1}, Border);
    ImVec2 text = font->CalcTextSizeA(10.f, FLT_MAX, 0, title);
    draw->AddRectFilled({position.x + 10, position.y - 4},
                        {position.x + 18 + text.x, position.y + 6}, Background);
    draw->AddText(font, 10.f, {position.x + 14, position.y - 5}, Text, title);
}
}

LoaderUi::LoaderUi(HINSTANCE module) : module_(module) {
    heading_ = ImGui::GetIO().FontDefault;
    Message(L"LeonWare is ready.");
    Refresh();
}

void LoaderUi::Message(const std::wstring& text) {
    messages_.push_back(Utf8(text));
    if (messages_.size() > 16)
        messages_.erase(messages_.begin());
}

void LoaderUi::Refresh() {
    targets_ = FindTargets();
    if (std::none_of(targets_.begin(), targets_.end(),
                     [&](const Target& target) { return target.pid == selected_; }))
        selected_ = targets_.empty() ? 0 : targets_.front().pid;
    refresh_ = GetTickCount64() + 1000;
}

void LoaderUi::Start(bool unload) {
    if (!selected_ || operation_.valid())
        return;
    DWORD pid = selected_;
    Message(unload ? L"Unloading LeonWare..." : L"Loading LeonWare...");
    if (!unload) {
        auto target = std::find_if(targets_.begin(), targets_.end(),
                                   [&](const Target& item) { return item.pid == pid; });
        if (target != targets_.end()) {
            ShowWindowAsync(target->window, SW_RESTORE);
            SetForegroundWindow(target->window);
        }
    }
    operation_ = std::async(std::launch::async, [pid, unload] {
        std::wstring error;
        bool success = unload ? Unload(pid, error) : Inject(pid, error);
        if (!success)
            return error;
        return std::wstring(unload ? L"Module unloaded." : L"Loaded. Right Shift opens the menu.");
    });
}

void LoaderUi::Reset() {
    if (operation_.valid())
        return;
    messages_.clear();
    Message(L"Выгружаю модуль и удаляю настройки...");
    operation_ = std::async(std::launch::async, [] {
        std::wstring error;
        return ResetApplication(error) ? L"Сброс завершён. Сохранённые настройки удалены." : error;
    });
}

void LoaderUi::Draw(Renderer& renderer) {
    ImGui::SetNavCursorVisible(false);
    ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));
    if (GetTickCount64() >= refresh_)
        Refresh();
    if (operation_.valid() &&
        operation_.wait_for(std::chrono::milliseconds(0)) == std::future_status::ready)
        Message(operation_.get());
    bool busy = operation_.valid();
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize({517, 387});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("##leonware-loader", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled({0, 0}, {517, 387}, Background);
    draw->AddRect({0, 0}, {516, 386}, IM_COL32(3, 9, 12, 255));
    draw->AddRect({1, 1}, {515, 385}, IM_COL32(57, 68, 72, 255));
    draw->AddRect({4, 4}, {512, 382}, Border);
    draw->AddRectFilledMultiColor({6, 6}, {258, 7}, IM_COL32(72, 176, 200, 255),
                                  IM_COL32(190, 115, 202, 255), IM_COL32(190, 115, 202, 255),
                                  IM_COL32(72, 176, 200, 255));
    draw->AddRectFilledMultiColor({258, 6}, {511, 7}, IM_COL32(190, 115, 202, 255),
                                  IM_COL32(192, 205, 81, 255), IM_COL32(192, 205, 81, 255),
                                  IM_COL32(190, 115, 202, 255));
    Group(draw, "Client information", {24, 30}, {178, 48}, heading_);
    draw->AddText({38, 45}, Accent, "LeonWare");
    draw->AddText({38 + ImGui::CalcTextSize("LeonWare").x + 8, 45}, Muted, "26.2 / x64");
    Group(draw, "Player information", {24, 94}, {178, 66}, heading_);
    StateView state(selected_);
    bool loaded = state.state && Read(state.state->ready) == 1;
    std::string name = loaded && Read(state.state->telemetryValid) ? state.state->playerName : "--";
    draw->AddText({38, 110}, Text, ("Player: " + name).c_str());
    draw->AddText({38, 129}, loaded ? Accent : Muted,
                  loaded ? "Module loaded" : "Module not loaded");
    Group(draw, "Options", {24, 176}, {178, 187}, heading_);
    if (Button(draw, busy ? "Working..." : "Load module", {51, 190}, selected_ && !busy, heading_))
        Start(false);
    if (Button(draw, "Unload module", {51, 224}, loaded && !busy, heading_))
        Start(true);
    if (Button(draw, "Unload & reset", {51, 258}, !busy, heading_))
        Reset();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Выгрузить модуль, удалить настройки и очистить сообщения загрузчика.");
    if (Button(draw, "Refresh", {51, 292}, !busy, heading_)) {
        Refresh();
        Message(targets_.empty() ? L"Start Minecraft 26.2." : L"Minecraft list refreshed.");
    }
    if (Button(draw, "Exit", {51, 326}, !busy, heading_))
        renderer.closing = true;
    Group(draw, "Game selection", {225, 30}, {268, 117}, heading_);
    draw->AddRectFilled({249, 53}, {469, 127}, IM_COL32(32, 43, 48, 255));
    draw->AddRect({248, 52}, {469, 127}, IM_COL32(3, 11, 15, 255));
    ImGui::SetCursorScreenPos({250, 55});
    ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(25, 35, 40, 255));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(37, 49, 54, 255));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive, IM_COL32(37, 49, 54, 255));
    ImGui::BeginChild("##targets", {217, 70}, ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground);
    if (targets_.empty())
        ImGui::TextColored({.5f, .56f, .58f, 1}, "Start Minecraft 26.2");
    for (const auto& target : targets_) {
        std::string title = Utf8(target.title) + "  [" + std::to_string(target.pid) + "]";
        ImGui::PushStyleColor(ImGuiCol_Text, selected_ == target.pid ? Accent : Text);
        if (ImGui::Selectable(title.c_str(), selected_ == target.pid, 0, {0, 18}))
            selected_ = target.pid;
        ImGui::PopStyleColor();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor(3);
    Group(draw, "Status", {225, 164}, {268, 199}, heading_);
    draw->AddRectFilled({249, 188}, {469, 343}, IM_COL32(32, 43, 48, 255));
    draw->AddRect({248, 187}, {469, 343}, IM_COL32(3, 11, 15, 255));
    ImGui::SetCursorScreenPos({257, 193});
    ImGui::BeginChild("##messages", {205, 144}, ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground);
    ImGui::PushStyleColor(ImGuiCol_Text, Text);
    ImGui::PushTextWrapPos();
    for (const auto& message : messages_)
        ImGui::TextUnformatted(message.c_str());
    ImGui::TextUnformatted("Right Shift: menu");
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::EndChild();
    if (Hit("##licenses", {418, 366}, {70, 13}))
        ImGui::OpenPopup("Licenses");
    draw->AddText({434, 367}, Muted, "Licenses");
    if (Hit("##minimize", {468, 10}, {15, 13}))
        ShowWindow(renderer.window, SW_MINIMIZE);
    draw->AddLine({472, 18}, {479, 18}, Muted);
    if (Hit("##close", {488, 10}, {15, 13}, !busy))
        renderer.closing = true;
    draw->AddLine({492, 12}, {498, 18}, Muted);
    draw->AddLine({498, 12}, {492, 18}, Muted);
    ImGui::SetNextWindowSize({480, 300}, ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal("Licenses", nullptr, ImGuiWindowFlags_NoResize)) {
        ImGui::BeginChild("##notices", {0, 245});
        auto notices = ResourceBytes(module_, kNoticesResource);
        ImGui::PushTextWrapPos();
        ImGui::TextUnformatted(reinterpret_cast<const char*>(notices.data()),
                               reinterpret_cast<const char*>(notices.data() + notices.size()));
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
        if (ImGui::Button("Close"))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}
}
