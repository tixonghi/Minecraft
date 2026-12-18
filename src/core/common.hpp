#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <cstdint>
#include <string>
#include <vector>
#include <windows.h>
#include "feature_options.hpp"

namespace leon {
constexpr DWORD kMagic = 0x42544632;
constexpr UINT kWakeMessage = WM_APP + 0x2B1;
constexpr wchar_t kMenuClass[] = L"Leon.Internal.Menu.v1";
constexpr wchar_t kWatermarkClass[] = L"Leon.Watermark.v1";
struct BindingState {
    volatile LONG key = 0;
    volatile LONG mode = 0;
};
struct ItemBinding {
    char item[128]{};
    volatile LONG key = 0;
};
struct NetworkBox {
    double minimum[3]{}, maximum[3]{};
    unsigned color = 0;
};
struct NotificationMessage {
    char text[512]{};
    LONG kind = 0;
};
struct SharedState {
    DWORD magic = kMagic;
    DWORD version = 1;
    volatile LONG ready = 0;
    volatile LONG unload = 0;
    volatile LONG visible = 1;
    volatile LONG capture = 0;
    volatile LONG captureApplied = 0;
    volatile LONG tab = 0;
    volatile LONG screenshot = 0;
    volatile LONG screenshotDone = 0;
    volatile LONG inputAttached = 0;
    volatile LONG cursorReleased = 0;
    DWORD targetThread = 0;
    wchar_t error[256]{};
    wchar_t screenshotPath[MAX_PATH]{};
    volatile LONG uiFrames = 0;
    volatile LONG presentFrames = 0;
    volatile LONG gameFps = 0;
    volatile LONG telemetryValid = 0;
    char playerName[128]{};
    volatile LONG renderWidth = 0;
    volatile LONG renderHeight = 0;
    volatile LONG logicTicks = 0;
    volatile LONG captureFrames = 0;
    volatile LONG espEnabled = 0;
    volatile LONG espReady = 0;
    volatile LONG espPlayers = 0;
    volatile LONG espBoxes = 0;
    volatile LONG espMicros = 0;
    volatile LONG espFrames = 0;
    volatile LONG noDelayEnabled = 0;
    volatile LONG noDelayValue = 0;
    volatile LONG noDelayReady = 0;
    volatile LONG itemUseDelay = 0;
    volatile LONG guiScale = 100;
    volatile LONG watermarkX = -1;
    volatile LONG watermarkY = -1;
    volatile LONG bindingCapture = 0;
    volatile LONG configRevision = 0;
    BindingState bindings[3]{};
    volatile LONG viewYaw = 0;
    volatile LONG viewPitch = 0;
    volatile LONG mouseResets = 0;
    volatile LONG noDelayTicks = 0;
    volatile LONG noDelayError = 0;
    volatile LONG screenOpen = 0;
    BindingState extraBindings[3]{};
    volatile LONG noSlowEnabled = 0;
    volatile LONG boatEnabled = 0;
    volatile LONG nameTagsEnabled = 0;
    volatile LONG bridgeReady = 0;
    volatile LONG bridgeError = 0;
    volatile LONG boatMode = 0;
    volatile LONG boatHorizontal = 1;
    volatile LONG boatVertical = 1;
    volatile LONG boatHorizontalSpeed = 200;
    volatile LONG boatVerticalSpeed = 100;
    volatile LONG nameTagsDrawn = 0;
    volatile LONG noSlowTicks = 0;
    volatile LONG noSlowOverrides = 0;
    volatile LONG boatBoosts = 0;
    volatile LONG nameTagIcons = 0;
    volatile LONG nameTagAtlasError = 0;
    BindingState featureBindings[5]{};
    FeatureOptions features{};
    char customItems[3][128]{};
    char friends[4096]{};
    char notification[512]{};
    volatile LONG notificationSequence = 0;
    volatile LONG swapActions = 0;
    volatile LONG swapSlowed = 0;
    volatile LONG pearlThrows = 0;
    volatile LONG friendChanges = 0;
    volatile LONG configLoads = 0;
    BindingState flightBindings[2]{};
    BindingState aimBinding{};
    volatile LONG aimReady = 0;
    volatile LONG aimError = 0;
    volatile LONG aimTarget = -1;
    volatile LONG aimCandidates = 0;
    volatile LONG aimCorrections = 0;
    volatile LONG aimSamples = 0;
    volatile LONG aimLoss = 0;
    volatile LONG aimLearnedSpeed = 0;
    volatile LONG aimMicros = 0;
    volatile LONG aimCircleRadius = 0;
    volatile LONG aimUserMotion = 0;
    volatile LONG aimInside = 0;
    volatile LONG captureBackend = 0;
    volatile LONG captureError = 0;
    volatile LONG captureSurfaceFrames = 0;
    volatile LONG captureMicros = 0;
    BindingState triggerBinding{};
    BindingState hudBinding{};
    volatile LONG keybindsX = -1;
    volatile LONG keybindsY = -1;
    volatile LONG arrayListX = -1;
    volatile LONG arrayListY = -1;
    volatile LONG triggerReady = 0;
    volatile LONG triggerError = 0;
    volatile LONG triggerTarget = -1;
    volatile LONG triggerAttacks = 0;
    volatile LONG triggerCriticalHits = 0;
    volatile LONG triggerSprintDrops = 0;
    volatile LONG triggerTicks = 0;
    volatile LONG triggerPhase = 0;
    volatile LONG triggerMicros = 0;
    volatile LONG hudKeybindRows = 0;
    volatile LONG hudArrayRows = 0;
    BindingState newBindings[6]{};
    ItemBinding itemBindings[10]{};
    volatile LONG itemBindRequest = 0;
    volatile LONG nativeFeatureError = 0;
    volatile LONG backtrackQueued = 0;
    volatile LONG fakeLagQueued = 0;
    volatile LONG bindsUses = 0;
    volatile LONG shieldAttacks = 0;
    volatile LONG itemBindPulses = 0;
    BindingState expansionBindings[6]{};
    volatile LONG freeCamActive = 0;
    volatile LONG notificationsX = -1;
    volatile LONG notificationsY = -1;
    volatile LONG notificationLock = 0;
    NotificationMessage notificationHistory[16]{};
    volatile LONG hudBlurReady = 0;
    volatile LONG hudBlurMicros = 0;
};
inline std::wstring MappingName(DWORD pid) {
    return L"Local\\Leon.Menu." + std::to_wstring(pid);
}
inline LONG Read(const volatile LONG& value) {
    return InterlockedCompareExchange(const_cast<volatile LONG*>(&value), 0, 0);
}
inline void Write(volatile LONG& value, LONG n) {
    InterlockedExchange(&value, n);
}
struct Target {
    DWORD pid;
    HWND window;
    std::wstring title;
};
std::vector<Target> FindTargets(bool includeTestHost = false);
std::wstring ExecutableDirectory();
std::wstring ErrorText(DWORD code = GetLastError());
void Log(const std::wstring& message);
}
