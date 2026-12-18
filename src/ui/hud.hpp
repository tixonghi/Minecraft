#pragma once
#include "menu.hpp"
#include <deque>

namespace leon {
class HudRenderer {
  public:
    void Fonts(ImFont* icons, ImFont* bitmap);
    void Draw(SharedState& state, WatermarkAnimation& watermark, float scale);

  private:
    ImVec2 Position(volatile LONG& x, volatile LONG& y, ImVec2 size, ImVec2 fallback) const;
    bool Begin(const char* name, SharedState& state, volatile LONG& x, volatile LONG& y,
               ImVec2& position, ImVec2 size, ImVec2& offset);
    void Keybinds(SharedState& state, float scale);
    void ArrayList(SharedState& state, float scale);
    void Notifications(SharedState& state, float scale);
    struct Toast {
        std::string text;
        LONG kind = 0;
        double appeared = 0;
    };
    std::deque<Toast> notices_;
    std::array<bool, unsigned(ModuleId::Count)> previousModules_{};
    bool modulesInitialized_ = false;
    LONG noticeSequence_ = 0;
    ImVec2 noticesGrab_{};
    ImFont* icons_ = nullptr;
    ImFont* small_ = nullptr;
    std::array<float, unsigned(ModuleId::Count)> keys_{}, array_{};
    ImVec2 keysGrab_{}, arrayGrab_{};
    float watermarkOpacity_ = 0, keysOpacity_ = 0, arrayOpacity_ = 0;
    float keysWidth_ = 0, arrayWidth_ = 0;
};
}
