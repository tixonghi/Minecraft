#pragma once
#include "common.hpp"
#include <string_view>

namespace leon {
enum class ModuleId : unsigned {
    Esp,
    NoDelay,
    Capture,
    NoSlow,
    Boat,
    NameTags,
    AutoSwap,
    AutoTotem,
    HitBox,
    Mcf,
    ClickPearl,
    ElytraSwap,
    ElytraRecast,
    AimAssist,
    TriggerBot,
    Hud,
    NoInteract,
    Backtrack,
    FakeLag,
    ShieldBreak,
    NoFriendDamage,
    Binds,
    InventoryMove,
    GhostHand,
    AspectRatio,
    FreeCam,
    FixHP,
    HitColor,
    AutoSprint,
    Count
};
inline constexpr unsigned ModuleConfigIds[]{1,  2,  3,  4,  5,  6,  7,  8,  9,  13, 14, 15, 16, 17,
                                            18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 35, 36, 320};
const char* ModuleName(ModuleId module);
volatile LONG& ModuleValue(SharedState& state, ModuleId module);
BindingState& ModuleBinding(SharedState& state, ModuleId module);
const BindingState& ModuleBinding(const SharedState& state, ModuleId module);
volatile LONG& ActionBinding(SharedState& state, unsigned index);
void Notify(SharedState& state, const std::string& message, LONG kind = 0);
std::vector<NotificationMessage> ReadNotifications(SharedState& state, LONG& sequence);
std::string KeyName(int key);
std::string ExportSettings(const SharedState& state);
bool ImportSettings(SharedState& state, std::string_view code, std::string& error);
bool CopySettings(HWND owner, const SharedState& state);
bool PasteSettings(HWND owner, SharedState& state, std::string& error);
void LoadSettings(SharedState& state);
bool SaveSettings(const SharedState& state);
bool DeleteSavedSettings(std::wstring& error);

class BindingController {
  public:
    void Update(SharedState& state, bool active);
    bool Holding() const;

  private:
    struct KeyState {
        bool down = false;
        bool holding = false;
        LONG key = 0;
        LONG mode = 0;
    };
    KeyState keys_[unsigned(ModuleId::Count)]{};
    LONG revision_ = 0;
};
bool CaptureBinding(SharedState& state, UINT message, WPARAM word, LPARAM value);
void CaptureItemUse(SharedState& state, UINT message, WPARAM word, LPARAM value);
}
