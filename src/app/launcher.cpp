#include "common.hpp"
#include "imgui.h"
#include "injector.hpp"
#include "menu.hpp"
#include "renderer.hpp"
#include "resources.hpp"
#include "frame_clock.hpp"
#include "loader_ui.hpp"
#include "settings.hpp"
#include <algorithm>
#include <cstdio>
#include <shellapi.h>

using namespace leon;
static void Print(const std::wstring& value) {
    std::wstring line = value + L"\r\n";
    int length = WideCharToMultiByte(CP_UTF8, 0, line.c_str(), int(line.size()), nullptr, 0,
                                     nullptr, nullptr);
    std::string bytes(length, ' ');
    WideCharToMultiByte(CP_UTF8, 0, line.c_str(), int(line.size()), bytes.data(), length, nullptr,
                        nullptr);
    DWORD written;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), bytes.data(), DWORD(bytes.size()), &written,
              nullptr);
}
static bool TargetAllowed(DWORD pid, bool tests) {
    for (auto& t : FindTargets(tests))
        if (t.pid == pid)
            return true;
    return false;
}
static int RunPreview(HINSTANCE instance, const wchar_t* screenshot, int tab) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    auto previous = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Renderer renderer;
    if (!renderer.Create(instance, nullptr, 312, 250, L"LeonWare preview", true)) {
        renderer.Destroy();
        return 1;
    }
    renderer.SetOpacity(1.f);
    if (!screenshot)
        ShowWindow(renderer.window, SW_SHOWNORMAL);
    SharedState state{};
    state.tab = tab;
    MenuAnimation animation;
    int frames = 0;
    bool result = true;
    FrameClock clock;
    while (!renderer.closing && !Read(state.unload)) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        renderer.FrameBegin();
        DrawMenu(state, animation, renderer.scale, {}, 1.f, false);
        const wchar_t* path = (screenshot && frames == 10) ? screenshot : nullptr;
        result = renderer.FrameEnd(path);
        if (path)
            break;
        renderer.SetCaptureExcluded(Read(state.capture) != 0);
        ++frames;
        clock.Wait(120);
    }
    renderer.Destroy();
    if (previous)
        SetThreadDpiAwarenessContext(previous);
    CoUninitialize();
    return result ? 0 : 1;
}
static int RunGui(HINSTANCE instance, const wchar_t* screenshot = nullptr) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    Renderer renderer;
    if (!renderer.Create(instance, nullptr, 517, 387, L"LeonWare | Minecraft 26.2", false, false,
                         true)) {
        MessageBoxW(nullptr, L"D3D11 initialization failed.", L"LeonWare", MB_ICONERROR);
        renderer.Destroy();
        CoUninitialize();
        return 1;
    }
    if (!screenshot)
        ShowWindow(renderer.window, SW_SHOWNORMAL);
    LoaderUi ui(instance);
    FrameClock clock;
    int frames = 0;
    bool saved = true;
    while (!renderer.closing) {
        MSG message{};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        renderer.FrameBegin();
        ui.Draw(renderer);
        const wchar_t* path = screenshot && frames == 10 ? screenshot : nullptr;
        saved = renderer.FrameEnd(path);
        if (path)
            break;
        ++frames;
        clock.Wait(120);
    }
    renderer.Destroy();
    CoUninitialize();
    return saved ? 0 : 1;
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
        return 1;
    std::vector<std::wstring> args(argv, argv + argc);
    LocalFree(argv);
    if (argc == 1)
        return RunGui(instance);
    auto has = [&](const wchar_t* flag) {
        return std::find(args.begin(), args.end(), flag) != args.end();
    };
    if (args[1] == L"--licenses") {
        auto notices = ResourceBytes(instance, kNoticesResource);
        DWORD written;
        WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), notices.data(), DWORD(notices.size()), &written,
                  nullptr);
        return notices.empty() ? 1 : 0;
    }
    if (args[1] == L"--preview" || args[1] == L"--preview-shot") {
        int tab = 0;
        for (int i = 2; i + 1 < argc; ++i)
            if (args[i] == L"--tab")
                tab = std::clamp(_wtoi(args[i + 1].c_str()), 0, 3);
        return RunPreview(
            instance, args[1] == L"--preview-shot" && argc >= 3 ? args[2].c_str() : nullptr, tab);
    }
    if (args[1] == L"--list") {
        for (auto& t : FindTargets(has(L"--test-host")))
            Print(std::to_wstring(t.pid) + L"\t" + t.title);
        return 0;
    }
    if (args[1] == L"--loader-shot" && argc >= 3)
        return RunGui(instance, args[2].c_str());
    if (argc < 3) {
        Print(L"Usage: --list | --inject PID | --unload PID | --status PID | --capture PID on/off "
              L"| --tab PID 0..3 | --show PID | --hide PID | --screenshot PID path");
        return 2;
    }
    DWORD pid = wcstoul(args[2].c_str(), nullptr, 10);
    if (args[1] == L"--status") {
        StateView v(pid);
        if (!v.state) {
            Print(L"module=" + std::to_wstring(IsModuleLoaded(pid, L"Leon.Internal.dll")) +
                  L" ready=0");
            return 1;
        }
        Print(L"module=" + std::to_wstring(IsModuleLoaded(pid, L"Leon.Internal.dll")) + L" ready=" +
              std::to_wstring(Read(v.state->ready)) + L" hook=" +
              std::to_wstring(Read(v.state->inputAttached)) + L" cursor=" +
              std::to_wstring(Read(v.state->cursorReleased)) + L" capture=" +
              std::to_wstring(Read(v.state->captureApplied)) + L" visible=" +
              std::to_wstring(Read(v.state->visible)) + L" frames=" +
              std::to_wstring(Read(v.state->uiFrames)) + L" presents=" +
              std::to_wstring(Read(v.state->presentFrames)) + L" fps=" +
              std::to_wstring(Read(v.state->gameFps)) + L" telemetry=" +
              std::to_wstring(Read(v.state->telemetryValid)) + L" player=" +
              std::wstring(v.state->playerName, v.state->playerName + strlen(v.state->playerName)) +
              L" filtered=" + std::to_wstring(Read(v.state->captureFrames)) + L" frame=" +
              std::to_wstring(Read(v.state->renderWidth)) + L"x" +
              std::to_wstring(Read(v.state->renderHeight)) + L" ticks=" +
              std::to_wstring(Read(v.state->logicTicks)) + L" esp=" +
              std::to_wstring(Read(v.state->espEnabled)) + L" espReady=" +
              std::to_wstring(Read(v.state->espReady)) + L" players=" +
              std::to_wstring(Read(v.state->espPlayers)) + L" boxes=" +
              std::to_wstring(Read(v.state->espBoxes)) + L" espUs=" +
              std::to_wstring(Read(v.state->espMicros)) + L" noDelay=" +
              std::to_wstring(Read(v.state->noDelayEnabled)) + L" noDelayReady=" +
              std::to_wstring(Read(v.state->noDelayReady)) + L" delay=" +
              std::to_wstring(Read(v.state->itemUseDelay)) + L" delayTicks=" +
              std::to_wstring(Read(v.state->noDelayTicks)) + L" delayError=" +
              std::to_wstring(Read(v.state->noDelayError)) + L" guiScale=" +
              std::to_wstring(Read(v.state->guiScale)) + L" yaw=" +
              std::to_wstring(Read(v.state->viewYaw)) + L" pitch=" +
              std::to_wstring(Read(v.state->viewPitch)) + L" captureBackend=" +
              std::to_wstring(Read(v.state->captureBackend)) + L" captureError=" +
              std::to_wstring(Read(v.state->captureError)) + L" surfaceFrames=" +
              std::to_wstring(Read(v.state->captureSurfaceFrames)) + L" captureUs=" +
              std::to_wstring(Read(v.state->captureMicros)) + L" triggerReady=" +
              std::to_wstring(Read(v.state->triggerReady)) + L" triggerError=" +
              std::to_wstring(Read(v.state->triggerError)) + L" triggerAttacks=" +
              std::to_wstring(Read(v.state->triggerAttacks)) + L" criticals=" +
              std::to_wstring(Read(v.state->triggerCriticalHits)) + L" sprintDrops=" +
              std::to_wstring(Read(v.state->triggerSprintDrops)) + L" error=" + v.state->error);
        return Read(v.state->ready) == 1 ? 0 : 1;
    }
    if (args[1] == L"--inject") {
        if (!TargetAllowed(pid, has(L"--test-host"))) {
            Print(L"PID must belong to a visible Minecraft Java window.");
            return 2;
        }
        std::wstring error;
        bool ok = Inject(pid, error);
        Print(ok ? L"Loaded" : error);
        return ok ? 0 : 1;
    }
    if (args[1] == L"--unload") {
        std::wstring error;
        bool ok = Unload(pid, error);
        Print(ok ? L"Unloaded; module absent" : error);
        return ok ? 0 : 1;
    }
    StateView view(pid);
    if (!view.state) {
        Print(L"No Leon instance in this process.");
        return 1;
    }
    if (args[1] == L"--show")
        Write(view.state->visible, 1);
    else if (args[1] == L"--hide")
        Write(view.state->visible, 0);
    else if (args[1] == L"--config-export") {
        std::string code = ExportSettings(*view.state);
        Print(std::wstring(code.begin(), code.end()));
    } else if (args[1] == L"--config-load" && argc >= 4) {
        std::string code, error;
        for (wchar_t character : args[3])
            code.push_back(character < 128 ? static_cast<char>(character) : '?');
        bool ok = ImportSettings(*view.state, code, error);
        Print(ok ? L"Config loaded" : std::wstring(error.begin(), error.end()));
        return ok ? 0 : 1;
    } else if (args[1] == L"--nodelay" && argc >= 4) {
        Write(view.state->noDelayEnabled, args[3] == L"on" ? 1 : 0);
    } else if (args[1] == L"--esp" && argc >= 4) {
        Write(view.state->espEnabled, args[3] == L"on" ? 1 : 0);
        Print(L"espReady=" + std::to_wstring(Read(view.state->espReady)));
        return Read(view.state->espReady) == 1 ? 0 : 1;
    } else if (args[1] == L"--capture" && argc >= 4) {
        Write(view.state->capture, args[3] == L"on" ? 1 : 0);
        for (int i = 0; i < 100 && Read(view.state->captureApplied) != Read(view.state->capture);
             ++i)
            Sleep(10);
        Print(L"captureApplied=" + std::to_wstring(Read(view.state->captureApplied)));
        return Read(view.state->captureApplied) == Read(view.state->capture) ? 0 : 1;
    } else if (args[1] == L"--tab" && argc >= 4)
        Write(view.state->tab, std::clamp(_wtoi(args[3].c_str()), 0, 3));
    else if (args[1] == L"--screenshot" && argc >= 4) {
        if (args[3].size() >= MAX_PATH)
            return 2;
        wcscpy_s(view.state->screenshotPath, args[3].c_str());
        Write(view.state->screenshotDone, 0);
        Write(view.state->screenshot, has(L"--clean")   ? 4
                                      : has(L"--frame") ? 3
                                                        : (has(L"--watermark") ? 2 : 1));
        for (int i = 0; i < 300 && !Read(view.state->screenshotDone); ++i)
            Sleep(10);
        bool ok = Read(view.state->screenshotDone) == 1;
        Print(ok ? L"Screenshot saved" : L"Screenshot failed");
        return ok ? 0 : 1;
    } else {
        Print(L"Unknown command.");
        return 2;
    }
    return 0;
}
