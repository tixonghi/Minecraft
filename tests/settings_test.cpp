#include "settings.hpp"
#include <cassert>
#include <cctype>
#include <cstdio>
#include <cstddef>
#include <fstream>

using namespace leon;
int main() {
    SharedState source{};
    source.features.inventoryMove = 1;
    source.features.inventoryMode = 1;
    source.features.inventoryDelay = 125;
    source.features.ghostHand = 1;
    source.features.aspectRatio = 1;
    source.features.aspectValue = 135;
    source.features.freeCam = 1;
    source.features.freeFreeze = 1;
    source.features.fixHP = 1;
    source.features.aimNormalSmooth = 73;
    source.features.hitAirMinimum = 350;
    source.features.hitAirMaximum = 450;
    source.features.hitGroundMinimum = 750;
    source.features.hitGroundMaximum = 950;
    source.features.espItems = 1;
    source.features.nameItems = 1;
    source.notificationsX = 45000;
    source.notificationsY = 75000;
    ModuleBinding(source, ModuleId::FreeCam).key = 'U';
    LONG noticeSequence = 0;
    for (int index = 0; index < 20; ++index)
        Notify(source, std::to_string(index), index % 3);
    auto notices = ReadNotifications(source, noticeSequence);
    assert(notices.size() == 16 && std::string(notices.front().text) == "4");
    assert(std::string(notices.back().text) == "19" && notices.back().kind == 1);
    assert(ReadNotifications(source, noticeSequence).empty());
    source.espEnabled = 1;
    source.noDelayEnabled = 1;
    source.capture = 1;
    source.noSlowEnabled = 1;
    source.boatEnabled = 1;
    source.nameTagsEnabled = 1;
    source.boatMode = 1;
    source.boatHorizontalSpeed = 375;
    source.boatVerticalSpeed = 150;
    source.features.autoSwap = 1;
    source.features.autoTotem = 1;
    source.features.mcf = 1;
    source.features.swapBypass = 1;
    source.features.swapDelay = 350;
    source.features.swapFirstKey = 'V';
    source.features.elytraSwap = 1;
    source.features.elytraRecast = 1;
    source.features.elytraKey = 'K';
    source.features.nameEnchantments = 0;
    source.features.aimAssist = 1;
    source.features.aimFov = 360;
    source.features.aimMode = 3;
    source.features.aimPoint = 2;
    source.features.aimDistance = 100;
    source.features.aimTargets = 7;
    source.features.aimYawMinimum = 120;
    source.features.aimYawMaximum = 230;
    source.features.aimPitchMinimum = 40;
    source.features.aimPitchMaximum = 90;
    source.features.aimNormalYawMinimum = 360;
    source.features.aimNormalYawMaximum = 720;
    source.features.aimNormalPitchMinimum = 90;
    source.features.aimNormalPitchMaximum = 180;
    source.features.triggerBot = 1;
    source.features.triggerCpsMinimum = 10;
    source.features.triggerCpsMaximum = 16;
    source.features.triggerCriticals = 1;
    source.features.noInteract = 1;
    source.features.backtrack = 1;
    source.features.backtrackDelay = 420;
    source.features.fakeLag = 1;
    source.features.fakeLagDelay = 320;
    source.features.shieldBreak = 1;
    source.features.noFriendDamage = 1;
    source.features.binds = 1;
    source.features.triggerDoors = 1;
    strcpy_s(source.itemBindings[0].item, "minecraft:ender_pearl");
    source.itemBindings[0].key = 'P';
    strcpy_s(source.itemBindings[9].item, "minecraft:firework_rocket");
    source.itemBindings[9].key = 'O';
    ModuleBinding(source, ModuleId::Binds).key = 'B';
    source.features.hudWatermark = 0;
    source.keybindsX = 12000;
    source.keybindsY = 22000;
    source.arrayListX = 80000;
    source.arrayListY = 33000;
    ModuleBinding(source, ModuleId::TriggerBot).key = 'T';
    ModuleBinding(source, ModuleId::Hud).key = 'H';
    ModuleBinding(source, ModuleId::AimAssist).key = 'Z';
    ModuleBinding(source, ModuleId::ElytraSwap).key = 'Y';
    strcpy_s(source.customItems[0], "minecraft:ender_pearl");
    strcpy_s(source.friends, "EspTarget\nДруг");
    ModuleBinding(source, ModuleId::Mcf).key = 'F';
    ModuleBinding(source, ModuleId::Mcf).mode = 1;
    ModuleBinding(source, ModuleId::NameTags).key = 'N';
    ModuleBinding(source, ModuleId::NoSlow).key = 'J';
    ModuleBinding(source, ModuleId::NoSlow).mode = 1;
    source.guiScale = 137;
    source.features.hudScale = 150;
    source.features.espProjection = 1;
    source.features.espStyle = 1;
    source.watermarkX = 43521;
    source.watermarkY = 98123;
    source.bindings[0].key = 'G';
    source.bindings[0].mode = 1;
    source.bindings[1].key = VK_XBUTTON1;
    std::string code = ExportSettings(source), error;
    for (unsigned char value : code)
        assert(std::isdigit(value));
    SharedState loaded{};
    bool imported = ImportSettings(loaded, code, error);
    if (!imported)
        std::fprintf(stderr, "%s\n%s\n", error.c_str(), code.c_str());
    assert(imported);
    assert(loaded.features.inventoryMove == 1 && loaded.features.inventoryDelay == 125);
    assert(loaded.features.ghostHand == 1 && loaded.features.aspectValue == 135);
    assert(loaded.features.freeFreeze == 1 && loaded.features.fixHP == 1);
    assert(loaded.features.aimNormalSmooth == 73 && loaded.features.hitAirMaximum == 450);
    assert(loaded.features.hitGroundMinimum == 750 && loaded.features.nameItems == 1);
    assert(loaded.notificationsX == 45000 && loaded.notificationsY == 75000);
    assert(ModuleBinding(loaded, ModuleId::FreeCam).key == 'U');
    assert(loaded.features.noInteract == 1 && loaded.features.backtrackDelay == 420);
    assert(loaded.features.fakeLagDelay == 320 && loaded.features.triggerDoors == 1);
    assert(loaded.features.binds == 1 && loaded.features.noFriendDamage == 1);
    assert(std::string(loaded.itemBindings[0].item) == "minecraft:ender_pearl");
    assert(std::string(loaded.itemBindings[9].item) == "minecraft:firework_rocket");
    assert(loaded.itemBindings[0].key == 'P' && loaded.itemBindings[9].key == 'O');
    assert(ModuleBinding(loaded, ModuleId::Binds).key == 'B');
    CaptureItemUse(loaded, WM_KEYDOWN, 'P', 0);
    assert(loaded.itemBindPulses == 1);
    loaded.itemBindPulses = 0;
    CaptureItemUse(loaded, WM_KEYDOWN, 'P', 1LL << 30);
    assert(loaded.itemBindPulses == 0);
    loaded.bindingCapture = 1010;
    assert(CaptureBinding(loaded, WM_KEYDOWN, 'L', 0));
    assert(loaded.itemBindings[9].key == 'L');
    loaded.itemBindings[9].key = 'O';
    assert(ExportSettings(loaded) == code);
    assert(loaded.watermarkX == 43521 && loaded.watermarkY == 98123);
    assert(loaded.guiScale == 137 && loaded.noDelayValue == 0);
    assert(loaded.features.hudScale == 150);
    assert(loaded.features.espProjection == 1 && loaded.features.espStyle == 1);
    assert(loaded.noSlowEnabled == 0 && loaded.boatEnabled == 1 && loaded.nameTagsEnabled == 1);
    assert(loaded.boatMode == 1 && loaded.boatHorizontalSpeed == 375 &&
           loaded.boatVerticalSpeed == 150);
    assert(ModuleBinding(loaded, ModuleId::NameTags).key == 'N');
    assert(loaded.features.autoSwap == 1 && loaded.features.autoTotem == 1);
    assert(loaded.features.elytraSwap == 1 && loaded.features.elytraRecast == 1);
    assert(loaded.features.elytraKey == 'K' && loaded.features.nameEnchantments == 0);
    assert(loaded.features.aimAssist == 1 && loaded.features.aimFov == 360);
    assert(loaded.features.aimDistance == 100 && loaded.features.aimTargets == 7);
    assert(loaded.features.aimMode == 3 && loaded.features.aimIgnore == 2);
    assert(loaded.features.aimPoint == 2);
    assert(loaded.features.aimYawMinimum == 120 && loaded.features.aimYawMaximum == 230);
    assert(loaded.features.aimPitchMinimum == 40 && loaded.features.aimPitchMaximum == 90);
    assert(loaded.features.aimNormalYawMinimum == 360 &&
           loaded.features.aimNormalYawMaximum == 720);
    assert(loaded.features.aimNormalPitchMinimum == 90 &&
           loaded.features.aimNormalPitchMaximum == 180);
    assert(loaded.features.triggerBot == 1 && loaded.features.triggerCriticals == 1);
    assert(loaded.features.triggerCpsMinimum == 10 && loaded.features.triggerCpsMaximum == 16);
    assert(loaded.features.hudWatermark == 0 && loaded.features.hudArrayList == 1);
    assert(loaded.keybindsX == 12000 && loaded.keybindsY == 22000);
    assert(loaded.arrayListX == 80000 && loaded.arrayListY == 33000);
    assert(ModuleBinding(loaded, ModuleId::TriggerBot).key == 'T');
    assert(ModuleBinding(loaded, ModuleId::Hud).key == 'H');
    assert(ModuleBinding(loaded, ModuleId::AimAssist).key == 'Z');
    assert(ModuleBinding(loaded, ModuleId::ElytraSwap).key == 'Y');
    assert(loaded.features.mcf == 0 && loaded.guiScale == 137);
    assert(loaded.features.swapDelay == 350 && loaded.features.swapFirstKey == 'V');
    assert(std::string(loaded.customItems[0]) == "minecraft:ender_pearl");
    assert(std::string(loaded.friends) == "EspTarget\nДруг");
    assert(loaded.bindings[0].key == 'G' && loaded.bindings[0].mode == 1);
    std::string changed = code;
    changed.back() = changed.back() == '9' ? '0' : changed.back() + 1;
    assert(!ImportSettings(loaded, changed, error));
    assert(ExportSettings(loaded) == code);
    source.features.aimYawMinimum = 500;
    assert(!ImportSettings(loaded, ExportSettings(source), error));
    assert(ExportSettings(loaded) == code);
    source.features.aimYawMinimum = 120;
    source.features.aimNormalYawMaximum = 200;
    assert(!ImportSettings(loaded, ExportSettings(source), error));
    assert(ExportSettings(loaded) == code);
    source.features.aimNormalYawMaximum = 720;
    source.features.aimNormalPitchMinimum = 190;
    assert(!ImportSettings(loaded, ExportSettings(source), error));
    assert(ExportSettings(loaded) == code);
    for (size_t length = 0; length < code.size(); ++length)
        assert(!ImportSettings(loaded, code.substr(0, length), error));
    assert(!ImportSettings(loaded, "2612999999999999999", error));
    assert(ImportSettings(loaded, "2612001010001125231007001017213009170250", error));
    assert(loaded.guiScale == 125);
    assert(loaded.features.hudScale == 100);
    assert(loaded.features.espProjection == 0 && loaded.features.espStyle == 0);
    assert(loaded.espEnabled == 0 && loaded.noDelayValue == 0);
    assert(loaded.watermarkX == -1 && loaded.bindings[0].key == 0);
    assert(loaded.nameTagsEnabled == 0 && loaded.noSlowEnabled == 0 && loaded.boatEnabled == 0);
    assert(loaded.boatHorizontalSpeed == 200 && loaded.boatVerticalSpeed == 100);
    assert(loaded.features.autoSwap == 0 && loaded.features.swapBypass == 0);
    assert(loaded.features.elytraSwap == 0 && loaded.features.elytraRecast == 0);
    assert(loaded.features.aimAssist == 0 && loaded.features.aimIgnore == 2);
    assert(loaded.features.aimYawMinimum == 240 && loaded.features.aimYawMaximum == 240);
    assert(loaded.features.aimMode == 0 && loaded.features.aimPoint == 0);
    assert(loaded.features.aimNormalYawMinimum == 240 &&
           loaded.features.aimNormalYawMaximum == 240);
    assert(loaded.features.aimNormalPitchMinimum == 240 &&
           loaded.features.aimNormalPitchMaximum == 240);
    assert(loaded.features.triggerBot == 0 && loaded.features.triggerSprint == 1);
    assert(loaded.features.hud == 1 && loaded.features.hudWatermark == 1);
    assert(loaded.keybindsX == -1 && loaded.arrayListX == -1);
    assert(loaded.features.nameEquipment == 1 && loaded.features.nameEnchantments == 1);
    assert(loaded.features.totemBypass == 1 && loaded.features.totemThreats == 271);
    assert(loaded.customItems[0][0] == 0 && loaded.friends[0] == 0);
    std::ofstream layout("artifacts/state-layout.json");
    layout << "{\"size\":" << sizeof(SharedState)
           << ",\"nativeFeatureError\":" << offsetof(SharedState, nativeFeatureError)
           << ",\"backtrackQueued\":" << offsetof(SharedState, backtrackQueued)
           << ",\"fakeLagQueued\":" << offsetof(SharedState, fakeLagQueued)
           << ",\"bindsUses\":" << offsetof(SharedState, bindsUses)
           << ",\"shieldAttacks\":" << offsetof(SharedState, shieldAttacks)
           << ",\"itemBindRequest\":" << offsetof(SharedState, itemBindRequest)
           << ",\"itemBindings\":" << offsetof(SharedState, itemBindings)
           << ",\"screenOpen\":" << offsetof(SharedState, screenOpen)
           << ",\"friends\":" << offsetof(SharedState, friends)
           << ",\"notification\":" << offsetof(SharedState, notification)
           << ",\"swapActions\":" << offsetof(SharedState, swapActions)
           << ",\"swapSlowed\":" << offsetof(SharedState, swapSlowed)
           << ",\"pearlThrows\":" << offsetof(SharedState, pearlThrows)
           << ",\"friendChanges\":" << offsetof(SharedState, friendChanges)
           << ",\"aimReady\":" << offsetof(SharedState, aimReady)
           << ",\"aimError\":" << offsetof(SharedState, aimError)
           << ",\"aimTarget\":" << offsetof(SharedState, aimTarget)
           << ",\"aimCandidates\":" << offsetof(SharedState, aimCandidates)
           << ",\"aimCorrections\":" << offsetof(SharedState, aimCorrections)
           << ",\"aimSamples\":" << offsetof(SharedState, aimSamples)
           << ",\"aimLoss\":" << offsetof(SharedState, aimLoss)
           << ",\"aimLearnedSpeed\":" << offsetof(SharedState, aimLearnedSpeed)
           << ",\"aimMicros\":" << offsetof(SharedState, aimMicros)
           << ",\"aimCircleRadius\":" << offsetof(SharedState, aimCircleRadius)
           << ",\"aimUserMotion\":" << offsetof(SharedState, aimUserMotion)
           << ",\"aimInside\":" << offsetof(SharedState, aimInside)
           << ",\"captureBackend\":" << offsetof(SharedState, captureBackend)
           << ",\"captureError\":" << offsetof(SharedState, captureError)
           << ",\"captureSurfaceFrames\":" << offsetof(SharedState, captureSurfaceFrames)
           << ",\"captureMicros\":" << offsetof(SharedState, captureMicros)
           << ",\"triggerReady\":" << offsetof(SharedState, triggerReady)
           << ",\"triggerError\":" << offsetof(SharedState, triggerError)
           << ",\"triggerTarget\":" << offsetof(SharedState, triggerTarget)
           << ",\"triggerAttacks\":" << offsetof(SharedState, triggerAttacks)
           << ",\"triggerCriticalHits\":" << offsetof(SharedState, triggerCriticalHits)
           << ",\"triggerSprintDrops\":" << offsetof(SharedState, triggerSprintDrops)
           << ",\"triggerTicks\":" << offsetof(SharedState, triggerTicks)
           << ",\"triggerPhase\":" << offsetof(SharedState, triggerPhase)
           << ",\"triggerMicros\":" << offsetof(SharedState, triggerMicros)
           << ",\"hudKeybindRows\":" << offsetof(SharedState, hudKeybindRows)
           << ",\"hudArrayRows\":" << offsetof(SharedState, hudArrayRows)
           << ",\"keybindsX\":" << offsetof(SharedState, keybindsX)
           << ",\"keybindsY\":" << offsetof(SharedState, keybindsY)
           << ",\"arrayListX\":" << offsetof(SharedState, arrayListX)
           << ",\"arrayListY\":" << offsetof(SharedState, arrayListY)
           << ",\"freeCamActive\":" << offsetof(SharedState, freeCamActive)
           << ",\"notificationsX\":" << offsetof(SharedState, notificationsX)
           << ",\"notificationsY\":" << offsetof(SharedState, notificationsY)
           << ",\"hudBlurReady\":" << offsetof(SharedState, hudBlurReady)
           << ",\"hudBlurMicros\":" << offsetof(SharedState, hudBlurMicros) << ",\"fields\":{";
    FeatureOptions defaults;
    bool first = true;
    for (const auto& field : FeatureFields) {
        if (!first)
            layout << ',';
        size_t offset = reinterpret_cast<uintptr_t>(&(defaults.*field.member)) -
                        reinterpret_cast<uintptr_t>(&defaults);
        layout << '\"' << field.id << "\":" << offsetof(SharedState, features) + offset;
        first = false;
    }
    layout << "}}";
    std::printf("Config roundtrip, numeric encoding, checksum, atomic rejection, truncation, "
                "defaults and unknown fields passed\n");
    return 0;
}
