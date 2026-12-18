#include "menu.hpp"
#include "module_settings.hpp"
#include "name_prefix.hpp"
#include "imgui_internal.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace leon;
int main() {
    ImU32 prefixColor = IM_COL32(230, 230, 230, 255);
    std::vector<std::pair<std::string, ImU32>> runs;
    auto prefix = ParseNamePrefix(L"§#55ffff★ §#aa00aaᴇᴛᴇʀɴɪᴛʏ", prefixColor, runs);
    assert(prefix == "★ ETERNITY" && runs.size() == 2);
    assert(runs[0].first == "★ " && runs[0].second == IM_COL32(85, 255, 255, 255));
    assert(runs[1].first == "ETERNITY" && runs[1].second == IM_COL32(170, 0, 170, 255));
    prefix = ParseNamePrefix(L"&b★ &5ETERNITY", prefixColor, runs);
    assert(prefix == "★ ETERNITY" && runs.size() == 2);
    prefix = ParseNamePrefix(L"§rꔨ", prefixColor, runs);
    assert(prefix == "DRAGON" && runs.size() == 1);
    assert(runs[0].second == IM_COL32(255, 85, 255, 255));
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {1024, 720};
    io.DeltaTime = 1.f / 60;
    io.Fonts->AddFontDefault();
    io.Fonts->Build();
    SharedState state;
    state.tab = 2;
    state.bridgeReady = state.noDelayReady = state.triggerReady = state.aimReady = 1;
    MenuAnimation animation;
    auto frame = [&]() {
        ImGui::NewFrame();
        DrawMenu(state, animation, 1.f, {100, 100});
        ImGui::Render();
    };
    auto window = [](const char* name) -> ImGuiWindow* {
        for (auto* candidate : ImGui::GetCurrentContext()->Windows)
            if (candidate->Active && std::strstr(candidate->Name, name))
                return candidate;
        return nullptr;
    };
    auto click = [&](ImVec2 position) {
        io.AddMousePosEvent(position.x, position.y);
        frame();
        io.AddMouseButtonEvent(0, true);
        frame();
        io.AddMouseButtonEvent(0, false);
        frame();
    };
    io.AddMousePosEvent(300, 220);
    for (unsigned index = 0; index < 4; ++index)
        frame();
    auto* page = window("##page2");
    assert(page && page->ScrollMax.y >= 330);
    assert(!page->ScrollbarY);
    for (unsigned index = 0; index < 3; ++index) {
        io.AddKeyEvent(ImGuiKey_Escape, true);
        frame();
        io.AddKeyEvent(ImGuiKey_Escape, false);
        frame();
    }
    click({300, 220});
    assert(!ImGui::GetCurrentContext()->NavCursorVisible);
    for (unsigned index = 0; index < 5; ++index) {
        io.AddMouseWheelEvent(0, -8);
        frame();
        frame();
    }
    assert(page->Scroll.y > 300);
    click({325, 100 + 529 - page->Scroll.y + 14});
    for (unsigned index = 0; index < 12; ++index)
        frame();
    auto* body = window("##settings-body");
    assert(body);
    click({body->Pos.x + body->Size.x * .5f, body->Pos.y + 18});
    assert(state.itemBindRequest == 1);
    state.itemBindRequest = 0;
    strcpy_s(state.itemBindings[0].item, "minecraft:ender_pearl");
    for (unsigned index = 0; index < 12; ++index)
        frame();
    body = window("##settings-body");
    assert(body);
    click({body->Pos.x + body->Size.x - 78, body->Pos.y + 18});
    assert(state.bindingCapture == 1001);
    assert(CaptureBinding(state, WM_KEYDOWN, 'K', 0));
    assert(state.itemBindings[0].key == 'K');
    click({body->Pos.x + body->Size.x - 24, body->Pos.y + 18});
    assert(state.itemBindings[0].item[0] == 0);
    io.AddKeyEvent(ImGuiKey_Escape, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Escape, false);
    state.tab = 1;
    for (unsigned index = 0; index < 16; ++index)
        frame();
    click({325, 307});
    for (unsigned index = 0; index < 16; ++index)
        frame();
    auto* freecamBody = window("##settings-body");
    assert(freecamBody && freecamBody->Size.x < 300);
    ImGui::DestroyContext();
    std::printf("Misc full-size scrolling, Binds add, capture and remove passed\n");
}
