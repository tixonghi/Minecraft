#pragma once
#include <windows.h>

namespace leon {
struct FeatureOptions {
    volatile LONG autoSwap = 0;
    volatile LONG autoTotem = 0;
    volatile LONG hitBox = 0;
    volatile LONG mcf = 0;
    volatile LONG clickPearl = 0;
    volatile LONG boatBox = 0;
    volatile LONG hitBoxXZ = 30;
    volatile LONG hitBoxY = 10;
    volatile LONG hitBoxVisible = 0;
    volatile LONG swapFirst = 0;
    volatile LONG swapSecond = 2;
    volatile LONG swapThirdEnabled = 0;
    volatile LONG swapThird = 3;
    volatile LONG swapBypass = 0;
    volatile LONG swapDelay = 150;
    volatile LONG swapFirstKey = 0;
    volatile LONG swapSecondKey = 0;
    volatile LONG totemAlways = 0;
    volatile LONG totemHealth = 8;
    volatile LONG totemThreats = 271;
    volatile LONG totemElytraHealth = 14;
    volatile LONG totemTntRadius = 6;
    volatile LONG totemTridentDistance = 45;
    volatile LONG totemKeepHead = 0;
    volatile LONG totemHeadHealth = 6;
    volatile LONG totemGoldenHealth = 1;
    volatile LONG totemReturn = 1;
    volatile LONG totemCooldown = 1;
    volatile LONG totemBypass = 1;
    volatile LONG totemDelay = 10;
    volatile LONG totemSaveEnchanted = 1;
    volatile LONG friendKey = 0;
    volatile LONG pearlKey = 0;
    volatile LONG pearlDelay = 50;
    volatile LONG pearlLegit = 1;
    volatile LONG nameEquipment = 1;
    volatile LONG nameEnchantments = 1;
    volatile LONG elytraSwap = 0;
    volatile LONG elytraRecast = 0;
    volatile LONG elytraKey = 0;
    volatile LONG fireworkKey = 0;
    volatile LONG fireworkLegit = 1;
    volatile LONG elytraDelay = 50;
    volatile LONG aimAssist = 0;
    volatile LONG aimFov = 60;
    volatile LONG aimCircle = 1;
    volatile LONG aimMode = 0;
    volatile LONG aimStrength = 35;
    volatile LONG aimTargets = 1;
    volatile LONG aimIgnore = 2;
    volatile LONG aimPoint = 0;
    volatile LONG aimDistance = 40;
    volatile LONG aimWalls = 0;
    volatile LONG aimYawMinimum = 240;
    volatile LONG aimYawMaximum = 240;
    volatile LONG aimPitchMinimum = 240;
    volatile LONG aimPitchMaximum = 240;
    volatile LONG triggerBot = 0;
    volatile LONG triggerVersion = 0;
    volatile LONG triggerReach = 30;
    volatile LONG triggerWalls = 0;
    volatile LONG triggerPlayers = 1;
    volatile LONG triggerUsing = 1;
    volatile LONG triggerCpsMinimum = 8;
    volatile LONG triggerCpsMaximum = 14;
    volatile LONG triggerRandom = 0;
    volatile LONG triggerRandomHits = 0;
    volatile LONG triggerCriticals = 0;
    volatile LONG triggerSprint = 1;
    volatile LONG triggerAimFilters = 1;
    volatile LONG hud = 1;
    volatile LONG hudWatermark = 1;
    volatile LONG hudKeybinds = 1;
    volatile LONG hudArrayList = 1;
    volatile LONG hudScale = 100;
    volatile LONG espProjection = 0;
    volatile LONG espStyle = 0;
    volatile LONG aimNormalYawMinimum = 240;
    volatile LONG aimNormalYawMaximum = 240;
    volatile LONG aimNormalPitchMinimum = 240;
    volatile LONG aimNormalPitchMaximum = 240;
    volatile LONG noInteract = 0;
    volatile LONG backtrack = 0;
    volatile LONG fakeLag = 0;
    volatile LONG shieldBreak = 0;
    volatile LONG noFriendDamage = 0;
    volatile LONG binds = 0;
    volatile LONG ignoreInteract = 1;
    volatile LONG ignoreEntity = 1;
    volatile LONG backtrackDelay = 150;
    volatile LONG backtrackRender = 1;
    volatile LONG fakeLagDelay = 100;
    volatile LONG fakeLagRender = 1;
    volatile LONG fakeLagKnockback = 1;
    volatile LONG shieldReach = 30;
    volatile LONG shieldAttack = 0;
    volatile LONG bindsBypass = 1;
    volatile LONG bindsLegit = 1;
    volatile LONG triggerDoors = 0;
    volatile LONG inventoryMove = 0;
    volatile LONG ghostHand = 0;
    volatile LONG aspectRatio = 0;
    volatile LONG freeCam = 0;
    volatile LONG fixHP = 0;
    volatile LONG aimNormalSmooth = 35;
    volatile LONG inventoryMode = 0;
    volatile LONG inventoryDelay = 80;
    volatile LONG inventoryFlush = 105;
    volatile LONG inventorySneak = 0;
    volatile LONG inventoryPortal = 1;
    volatile LONG inventoryRotate = 0;
    volatile LONG inventoryRotateSpeed = 20;
    volatile LONG ghostRange = 50;
    volatile LONG ghostFov = 30;
    volatile LONG ghostContainers = 15;
    volatile LONG aspectValue = 178;
    volatile LONG aspectHands = 1;
    volatile LONG espItems = 0;
    volatile LONG nameItems = 0;
    volatile LONG freeFreeze = 0;
    volatile LONG freeSpeed = 8;
    volatile LONG hitAirMinimum = 409;
    volatile LONG hitAirMaximum = 417;
    volatile LONG hitEarly = 380;
    volatile LONG hitGroundMinimum = 848;
    volatile LONG hitGroundMaximum = 944;
    volatile LONG hudNotifications = 1;
    volatile LONG fixAbsorption = 1;
    volatile LONG hitColor = 0;
    volatile LONG hitColorRgb = 0x66AAFF;
    volatile LONG hitColorAlpha = 350;
    volatile LONG aimNormalCurve = 25;
    volatile LONG autoSprint = 0;
};
struct FeatureField {
    unsigned id;
    volatile LONG FeatureOptions::* member;
    unsigned minimum;
    unsigned maximum;
};
inline constexpr FeatureField FeatureFields[]{
    {7, &FeatureOptions::autoSwap, 0, 1},
    {8, &FeatureOptions::autoTotem, 0, 1},
    {9, &FeatureOptions::hitBox, 0, 1},
    {13, &FeatureOptions::mcf, 0, 1},
    {14, &FeatureOptions::clickPearl, 0, 1},
    {40, &FeatureOptions::boatBox, 0, 300},
    {41, &FeatureOptions::hitBoxXZ, 0, 200},
    {42, &FeatureOptions::hitBoxY, 0, 200},
    {43, &FeatureOptions::hitBoxVisible, 0, 1},
    {50, &FeatureOptions::swapFirst, 0, 7},
    {51, &FeatureOptions::swapSecond, 0, 7},
    {52, &FeatureOptions::swapThirdEnabled, 0, 1},
    {53, &FeatureOptions::swapThird, 0, 7},
    {54, &FeatureOptions::swapBypass, 0, 1},
    {55, &FeatureOptions::swapDelay, 0, 1000},
    {57, &FeatureOptions::swapFirstKey, 0, 255},
    {58, &FeatureOptions::swapSecondKey, 0, 255},
    {60, &FeatureOptions::totemAlways, 0, 1},
    {61, &FeatureOptions::totemHealth, 0, 20},
    {62, &FeatureOptions::totemThreats, 0, 511},
    {63, &FeatureOptions::totemElytraHealth, 0, 20},
    {64, &FeatureOptions::totemTntRadius, 1, 20},
    {65, &FeatureOptions::totemTridentDistance, 5, 50},
    {66, &FeatureOptions::totemKeepHead, 0, 1},
    {67, &FeatureOptions::totemHeadHealth, 0, 20},
    {68, &FeatureOptions::totemGoldenHealth, 0, 1},
    {69, &FeatureOptions::totemReturn, 0, 1},
    {70, &FeatureOptions::totemCooldown, 0, 1},
    {71, &FeatureOptions::totemBypass, 0, 1},
    {72, &FeatureOptions::totemDelay, 0, 150},
    {73, &FeatureOptions::totemSaveEnchanted, 0, 1},
    {80, &FeatureOptions::friendKey, 0, 255},
    {81, &FeatureOptions::pearlKey, 0, 255},
    {82, &FeatureOptions::pearlDelay, 0, 300},
    {83, &FeatureOptions::pearlLegit, 0, 1},
    {84, &FeatureOptions::nameEquipment, 0, 1},
    {85, &FeatureOptions::nameEnchantments, 0, 1},
    {15, &FeatureOptions::elytraSwap, 0, 1},
    {16, &FeatureOptions::elytraRecast, 0, 1},
    {86, &FeatureOptions::elytraKey, 0, 255},
    {87, &FeatureOptions::fireworkKey, 0, 255},
    {88, &FeatureOptions::fireworkLegit, 0, 1},
    {89, &FeatureOptions::elytraDelay, 0, 150},
    {17, &FeatureOptions::aimAssist, 0, 1},
    {90, &FeatureOptions::aimFov, 0, 360},
    {91, &FeatureOptions::aimCircle, 0, 1},
    {92, &FeatureOptions::aimMode, 0, 3},
    {93, &FeatureOptions::aimStrength, 0, 100},
    {94, &FeatureOptions::aimTargets, 0, 7},
    {95, &FeatureOptions::aimIgnore, 0, 3},
    {96, &FeatureOptions::aimPoint, 0, 2},
    {97, &FeatureOptions::aimDistance, 0, 100},
    {98, &FeatureOptions::aimWalls, 0, 1},
    {200, &FeatureOptions::aimYawMinimum, 0, 720},
    {201, &FeatureOptions::aimYawMaximum, 0, 720},
    {202, &FeatureOptions::aimPitchMinimum, 0, 720},
    {203, &FeatureOptions::aimPitchMaximum, 0, 720},
    {204, &FeatureOptions::aimNormalYawMinimum, 0, 720},
    {205, &FeatureOptions::aimNormalYawMaximum, 0, 720},
    {206, &FeatureOptions::aimNormalPitchMinimum, 0, 720},
    {207, &FeatureOptions::aimNormalPitchMaximum, 0, 720},
    {18, &FeatureOptions::triggerBot, 0, 1},
    {19, &FeatureOptions::hud, 0, 1},
    {210, &FeatureOptions::triggerVersion, 0, 1},
    {211, &FeatureOptions::triggerReach, 5, 60},
    {212, &FeatureOptions::triggerWalls, 0, 1},
    {213, &FeatureOptions::triggerPlayers, 0, 1},
    {214, &FeatureOptions::triggerUsing, 0, 1},
    {215, &FeatureOptions::triggerCpsMinimum, 1, 20},
    {216, &FeatureOptions::triggerCpsMaximum, 1, 20},
    {217, &FeatureOptions::triggerRandom, 0, 2},
    {218, &FeatureOptions::triggerRandomHits, 0, 1},
    {219, &FeatureOptions::triggerCriticals, 0, 2},
    {220, &FeatureOptions::triggerSprint, 0, 1},
    {221, &FeatureOptions::triggerAimFilters, 0, 1},
    {230, &FeatureOptions::hudWatermark, 0, 1},
    {231, &FeatureOptions::hudKeybinds, 0, 1},
    {232, &FeatureOptions::hudArrayList, 0, 1},
    {233, &FeatureOptions::hudScale, 75, 175},
    {250, &FeatureOptions::espProjection, 0, 1},
    {251, &FeatureOptions::espStyle, 0, 1},
    {20, &FeatureOptions::noInteract, 0, 1},
    {21, &FeatureOptions::backtrack, 0, 1},
    {22, &FeatureOptions::fakeLag, 0, 1},
    {23, &FeatureOptions::shieldBreak, 0, 1},
    {24, &FeatureOptions::noFriendDamage, 0, 1},
    {25, &FeatureOptions::binds, 0, 1},
    {260, &FeatureOptions::ignoreInteract, 0, 1},
    {261, &FeatureOptions::ignoreEntity, 0, 1},
    {262, &FeatureOptions::backtrackDelay, 50, 500},
    {263, &FeatureOptions::backtrackRender, 0, 1},
    {264, &FeatureOptions::fakeLagDelay, 0, 1000},
    {265, &FeatureOptions::fakeLagRender, 0, 1},
    {266, &FeatureOptions::fakeLagKnockback, 0, 1},
    {267, &FeatureOptions::shieldReach, 10, 60},
    {268, &FeatureOptions::shieldAttack, 0, 1},
    {269, &FeatureOptions::bindsBypass, 0, 1},
    {270, &FeatureOptions::bindsLegit, 0, 1},
    {271, &FeatureOptions::triggerDoors, 0, 1},
    {26, &FeatureOptions::inventoryMove, 0, 1},
    {27, &FeatureOptions::ghostHand, 0, 1},
    {28, &FeatureOptions::aspectRatio, 0, 1},
    {29, &FeatureOptions::freeCam, 0, 1},
    {35, &FeatureOptions::fixHP, 0, 1},
    {272, &FeatureOptions::aimNormalSmooth, 0, 100},
    {273, &FeatureOptions::inventoryMode, 0, 1},
    {274, &FeatureOptions::inventoryDelay, 0, 500},
    {275, &FeatureOptions::inventoryFlush, 0, 500},
    {276, &FeatureOptions::inventorySneak, 0, 1},
    {277, &FeatureOptions::inventoryPortal, 0, 1},
    {278, &FeatureOptions::inventoryRotate, 0, 1},
    {279, &FeatureOptions::inventoryRotateSpeed, 1, 100},
    {280, &FeatureOptions::ghostRange, 10, 100},
    {281, &FeatureOptions::ghostFov, 5, 90},
    {282, &FeatureOptions::ghostContainers, 0, 127},
    {283, &FeatureOptions::aspectValue, 50, 350},
    {284, &FeatureOptions::aspectHands, 0, 1},
    {285, &FeatureOptions::espItems, 0, 1},
    {286, &FeatureOptions::nameItems, 0, 1},
    {287, &FeatureOptions::freeFreeze, 0, 1},
    {288, &FeatureOptions::freeSpeed, 1, 30},
    {289, &FeatureOptions::hitAirMinimum, 0, 1000},
    {290, &FeatureOptions::hitAirMaximum, 0, 1000},
    {291, &FeatureOptions::hitEarly, 0, 1000},
    {292, &FeatureOptions::hitGroundMinimum, 0, 1000},
    {293, &FeatureOptions::hitGroundMaximum, 0, 1000},
    {294, &FeatureOptions::hudNotifications, 0, 1},
    {295, &FeatureOptions::fixAbsorption, 0, 1},
    {36, &FeatureOptions::hitColor, 0, 1},
    {310, &FeatureOptions::hitColorRgb, 0, 16777215},
    {311, &FeatureOptions::hitColorAlpha, 0, 1000},
    {312, &FeatureOptions::aimNormalCurve, 0, 100},
    {320, &FeatureOptions::autoSprint, 0, 1},
};
}
