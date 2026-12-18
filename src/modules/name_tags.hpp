#pragma once
#include "common.hpp"
#include "game_bridge.hpp"
#include "imgui.h"
#include <unordered_map>

namespace leon {
class NameTags {
  public:
    void Initialize(HMODULE module, GameBridge* bridge, ImFont* font);
    void Begin(SharedState& state);
    void Draw(JNIEnv* env, jobject player, ImVec2 anchor, ImVec2 frame);
    bool DrawItem(const std::string& text, ImVec2 anchor, ImVec2 frame,
                  std::vector<ImVec4>& occupied);
    void Shutdown();
    bool Visible() const {
        return opacity_ > .001f;
    }

  private:
    struct Item {
        std::string id;
        int count = 1;
        std::vector<std::string> enchantments;
    };
    struct Tag {
        std::string prefix, name, health;
        std::vector<std::pair<std::string, ImU32>> prefixRuns;
        ImU32 color = IM_COL32(230, 230, 230, 255);
        std::vector<Item> items;
        ULONGLONG sampled = 0, seen = 0;
        float opacity = 0;
    };
    struct Icon {
        ImVec2 minimum{}, maximum{};
        float width = 22, height = 22;
    };
    bool LoadAtlas(HMODULE module);
    void Sample(JNIEnv* env, jobject player, Tag& tag);
    GameBridge* bridge_ = nullptr;
    ImFont* font_ = nullptr;
    unsigned texture_ = 0;
    LONG atlasError_ = 0;
    std::unordered_map<std::string, Icon> icons_;
    std::unordered_map<std::string, Tag> tags_;
    jmethodID name_ = nullptr;
    float opacity_ = 0;
    SharedState* state_ = nullptr;
};
}
