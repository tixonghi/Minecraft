#include "common.hpp"
#include "menu.hpp"
#include "internal_renderer.hpp"
#include "MinHook.h"
#include "frame_clock.hpp"
#include "telemetry.hpp"
#include "settings.hpp"
#include <algorithm>
#include <atomic>
#include <new>
#include <tlhelp32.h>

namespace leon {
static HMODULE moduleHandle = nullptr;
static SharedState* shared = nullptr;
static HHOOK inputHook = nullptr;
static HWND gameWindow = nullptr;
static InternalRenderer renderer;
static std::atomic<LONG> renderCallbacks{0};
static std::atomic<bool> stopRendering{false};
using SwapFn = BOOL(WINAPI*)(HDC);
static SwapFn originalSwap = nullptr;
using GlfwSwapFn = void (*)(void*);
static GlfwSwapFn originalGlfwSwap = nullptr;
static void* glfwSwapAddress = nullptr;
static void* swapAddress = nullptr;
using VulkanPresentFn = int32_t(WINAPI*)(void*, const void*);
static VulkanPresentFn originalVulkanPresent = nullptr;
static void* vulkanAddress = nullptr;
static bool vulkanHook = false;
static std::atomic<LONG> callbacks{0};
static std::atomic<bool> inputOpen{false}, restoreRequested{false}, restored{true};
static void* glfwWindow = nullptr;
using GetContextFn = void* (*)();
using GetModeFn = int (*)(void*, int);
using SetModeFn = void (*)(void*, int, int);
using GetNativeFn = HWND (*)(void*);
static GetContextFn getContext = nullptr;
static GetModeFn getMode = nullptr;
static SetModeFn setMode = nullptr;
static GetNativeFn getNative = nullptr;
static int savedCursor = 0;
static int cursorShows = 0;
constexpr int GLFW_CURSOR = 0x00033001, GLFW_CURSOR_NORMAL = 0x00034001;

static void ResolveGlfw() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE)
        return;
    MODULEENTRY32W entry{sizeof(entry)};
    if (Module32FirstW(snapshot, &entry))
        do {
            auto context = reinterpret_cast<GetContextFn>(
                GetProcAddress(entry.hModule, "glfwGetCurrentContext"));
            if (!context)
                continue;
            getContext = context;
            getMode =
                reinterpret_cast<GetModeFn>(GetProcAddress(entry.hModule, "glfwGetInputMode"));
            setMode =
                reinterpret_cast<SetModeFn>(GetProcAddress(entry.hModule, "glfwSetInputMode"));
            getNative =
                reinterpret_cast<GetNativeFn>(GetProcAddress(entry.hModule, "glfwGetWin32Window"));
            glfwSwapAddress =
                reinterpret_cast<void*>(GetProcAddress(entry.hModule, "glfwSwapBuffers"));
            break;
        } while (Module32NextW(snapshot, &entry));
    CloseHandle(snapshot);
}
static void RestoreCursor() {
    renderer.ResetMouse();
    if (glfwWindow && setMode && savedCursor && IsWindow(gameWindow))
        setMode(glfwWindow, GLFW_CURSOR, savedCursor);
    renderer.ResetMouse();
    while (cursorShows > 0) {
        ShowCursor(FALSE);
        --cursorShows;
    }
    glfwWindow = nullptr;
    savedCursor = 0;
    if (shared)
        Write(shared->cursorReleased, 0);
    restored = true;
    restoreRequested = false;
}
static BOOL WINAPI InternalSwap(HDC dc) {
    renderCallbacks.fetch_add(1, std::memory_order_acq_rel);
    bool rendered = false;
    if (WindowFromDC(dc) == gameWindow && GetCurrentThreadId() == shared->targetThread) {
        if (stopRendering.load())
            renderer.Shutdown();
        else
            rendered = renderer.Render(dc);
    }
    BOOL result = originalSwap(dc);
    if (rendered && result)
        InterlockedIncrement(&shared->presentFrames);
    renderCallbacks.fetch_sub(1, std::memory_order_acq_rel);
    return result;
}
static int32_t WINAPI InternalVulkanPresent(void* queue, const void* present) {
    renderCallbacks.fetch_add(1, std::memory_order_acq_rel);
    bool rendered = false;
    if (shared && GetCurrentThreadId() == shared->targetThread) {
        if (stopRendering.load())
            renderer.Shutdown();
        else
            rendered = renderer.RenderVulkan();
    }
    int32_t result = originalVulkanPresent(queue, present);
    if (rendered && result >= 0)
        InterlockedIncrement(&shared->presentFrames);
    renderCallbacks.fetch_sub(1, std::memory_order_acq_rel);
    return result;
}
static void InternalGlfwSwap(void* window) {
    renderCallbacks.fetch_add(1, std::memory_order_acq_rel);
    bool rendered = false;
    HDC dc = wglGetCurrentDC();
    if (dc && WindowFromDC(dc) == gameWindow && GetCurrentThreadId() == shared->targetThread) {
        if (stopRendering.load())
            renderer.Shutdown();
        else
            rendered = renderer.Render(dc);
    }
    originalGlfwSwap(window);
    if (rendered)
        InterlockedIncrement(&shared->presentFrames);
    renderCallbacks.fetch_sub(1, std::memory_order_acq_rel);
}
static LRESULT CALLBACK InputProc(int code, WPARAM wp, LPARAM lp) {
    callbacks.fetch_add(1, std::memory_order_acq_rel);
    if (code >= 0 && wp == PM_REMOVE) {
        auto* message = reinterpret_cast<MSG*>(lp);
        if (message->hwnd == gameWindow && !Read(shared->visible) && !Read(shared->screenOpen) &&
            Read(shared->features.binds) && GetForegroundWindow() == gameWindow)
            CaptureItemUse(*shared, message->message, message->wParam, message->lParam);
        if (stopRendering.load() && renderCallbacks.load() == 0)
            renderer.Shutdown();
        bool captured = message->hwnd == gameWindow && Read(shared->visible) &&
                        CaptureBinding(*shared, message->message, message->wParam, message->lParam);
        if (!stopRendering.load() && !captured)
            renderer.HandleMessage(message->message, message->wParam, message->lParam);
        if (captured)
            message->message = WM_NULL;
        bool rightShift = message->wParam == VK_RSHIFT ||
                          (message->wParam == VK_SHIFT && ((message->lParam >> 16) & 255) == 0x36);
        bool keyDown = message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN;
        bool keyUp = message->message == WM_KEYUP || message->message == WM_SYSKEYUP;
        if (message->hwnd == gameWindow && (keyDown || keyUp) && rightShift) {
            if (keyDown && !(message->lParam & (1LL << 30))) {
                Write(shared->visible, Read(shared->visible) ? 0 : 1);
                if (!Read(shared->visible))
                    Write(shared->bindingCapture, 0);
                renderer.ResetMouse();
            }
            message->message = WM_NULL;
        }
        bool open = !stopRendering.load() && Read(shared->visible) && Read(shared->ready) == 1 &&
                    GetForegroundWindow() == gameWindow;
        inputOpen = open;
        if (restoreRequested.load() || (!open && !restored.load()))
            RestoreCursor();
        if (open && message->hwnd == gameWindow) {
            if (!glfwWindow && getMode && setMode && getNative) {
                void* current = GetPropW(gameWindow, L"GLFW");
                if (!current && getContext)
                    current = getContext();
                if (current && getNative(current) == gameWindow) {
                    glfwWindow = current;
                    savedCursor = getMode(current, GLFW_CURSOR);
                    setMode(current, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
                    if (shared)
                        Write(shared->cursorReleased, 1);
                    restored = false;
                    constexpr UINT releaseKeys[] = {'W',      'A',      'S',       'D',
                                                    VK_SPACE, VK_SHIFT, VK_CONTROL};
                    for (UINT key : releaseKeys)
                        SendMessageW(gameWindow, WM_KEYUP, key, 0xC0000001);
                    SendMessageW(gameWindow, WM_LBUTTONUP, 0, 0);
                    SendMessageW(gameWindow, WM_RBUTTONUP, 0, 0);
                }
            }
            if (glfwWindow && getMode(glfwWindow, GLFW_CURSOR) != GLFW_CURSOR_NORMAL)
                setMode(glfwWindow, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            ClipCursor(nullptr);
            if (!glfwWindow && restored.load()) {
                int count = ShowCursor(TRUE);
                ++cursorShows;
                while (count < 0 && cursorShows < 32) {
                    count = ShowCursor(TRUE);
                    ++cursorShows;
                }
                restored = false;
            }
            bool mouse = message->message >= WM_MOUSEFIRST && message->message <= WM_MOUSELAST;
            bool keyboard = message->message >= WM_KEYFIRST && message->message <= WM_KEYLAST;
            if (message->message == WM_KEYDOWN && message->wParam != VK_F11)
                TranslateMessage(message);
            if (message->message == WM_INPUT) {
                DefWindowProcW(gameWindow, WM_INPUT, message->wParam, message->lParam);
                message->message = WM_NULL;
            } else if (mouse ||
                       (keyboard && message->wParam != VK_F11 && message->wParam != VK_MENU &&
                        message->message != WM_SYSKEYDOWN && message->message != WM_SYSKEYUP)) {
                message->message = WM_NULL;
            }
        }
        if (message->message == kWakeMessage)
            message->message = WM_NULL;
    }
    LRESULT result = CallNextHookEx(nullptr, code, wp, lp);
    callbacks.fetch_sub(1, std::memory_order_acq_rel);
    return result;
}
static bool FlushInput(HWND game, DWORD timeout) {
    DWORD_PTR result = 0;
    return SendMessageTimeoutW(game, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, timeout,
                               &result) != 0;
}
static bool DetachInput() {
    inputOpen = false;
    if (!restored.load()) {
        restoreRequested = true;
        PostMessageW(gameWindow, kWakeMessage, 0, 0);
        ULONGLONG deadline = GetTickCount64() + 3000;
        while (!restored.load() && IsWindow(gameWindow) && GetTickCount64() < deadline)
            Sleep(5);
        if (!restored.load() && IsWindow(gameWindow)) {
            wcscpy_s(shared->error,
                     L"Game input thread is busy. Unload will retry when it responds.");
            return false;
        }
    }
    if (inputHook) {
        if (!UnhookWindowsHookEx(inputHook)) {
            wcscpy_s(shared->error,
                     L"Could not remove the input hook. DLL retained for a safe retry.");
            return false;
        }
        inputHook = nullptr;
        Write(shared->inputAttached, 0);
    }
    if (IsWindow(gameWindow) && !FlushInput(gameWindow, 2000))
        return false;
    while (callbacks.load(std::memory_order_acquire) != 0)
        Sleep(1);
    return true;
}
static DWORD WINAPI Worker(void*) {
    HANDLE singleton = CreateMutexW(
        nullptr, TRUE, (L"Local\\Leon.Instance." + std::to_wstring(GetCurrentProcessId())).c_str());
    if (!singleton || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (singleton)
            CloseHandle(singleton);
        FreeLibraryAndExitThread(moduleHandle, 1);
    }
    HANDLE mapping =
        CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(SharedState),
                           MappingName(GetCurrentProcessId()).c_str());
    shared = mapping ? static_cast<SharedState*>(
                           MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState)))
                     : nullptr;
    if (!shared) {
        if (mapping)
            CloseHandle(mapping);
        ReleaseMutex(singleton);
        CloseHandle(singleton);
        FreeLibraryAndExitThread(moduleHandle, 2);
    }
    new (shared) SharedState{};
    LoadSettings(*shared);
    for (const auto& candidate : FindTargets(true)) {
        if (candidate.pid == GetCurrentProcessId()) {
            gameWindow = candidate.window;
            break;
        }
    }
    Telemetry telemetry;
    auto oldDpi = SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool hookLibrary = false;
    bool renderHook = false;
    if (gameWindow) {
        shared->targetThread = GetWindowThreadProcessId(gameWindow, nullptr);
        renderer.Bind(moduleHandle, gameWindow, shared);
        ResolveGlfw();
        if (telemetry.Connect()) {
            telemetry.Sample(*shared);
            renderer.PrepareEsp(telemetry.Environment(), telemetry.ClientClass());
            vulkanAddress = renderer.VulkanPresentAddress(telemetry.Environment());
        }
        swapAddress = glfwSwapAddress ? glfwSwapAddress
                                      : reinterpret_cast<void*>(GetProcAddress(
                                            GetModuleHandleW(L"gdi32.dll"), "SwapBuffers"));
        hookLibrary = MH_Initialize() == MH_OK;
        renderHook =
            hookLibrary && swapAddress &&
            MH_CreateHook(swapAddress,
                          glfwSwapAddress ? reinterpret_cast<void*>(InternalGlfwSwap)
                                          : reinterpret_cast<void*>(InternalSwap),
                          glfwSwapAddress ? reinterpret_cast<void**>(&originalGlfwSwap)
                                          : reinterpret_cast<void**>(&originalSwap)) == MH_OK &&
            MH_EnableHook(swapAddress) == MH_OK;
        if (hookLibrary && vulkanAddress)
            vulkanHook =
                MH_CreateHook(vulkanAddress, reinterpret_cast<void*>(InternalVulkanPresent),
                              reinterpret_cast<void**>(&originalVulkanPresent)) == MH_OK &&
                MH_EnableHook(vulkanAddress) == MH_OK;
        if (renderHook || vulkanHook)
            inputHook = SetWindowsHookExW(WH_GETMESSAGE, InputProc, nullptr, shared->targetThread);
        if (inputHook)
            Write(shared->inputAttached, 1);
    }
    bool installed = gameWindow && (renderHook || vulkanHook) && inputHook;
    if (installed) {
        Write(shared->captureApplied, 0);
        FrameClock clock;
        ULONGLONG sampleTime = GetTickCount64();
        ULONGLONG saveTime = sampleTime;
        std::string savedSettings = ExportSettings(*shared);
        BindingController bindings;
        ULONGLONG deadline = sampleTime + 12000;
        while (IsWindow(gameWindow) && !Read(shared->unload)) {
            InterlockedIncrement(&shared->logicTicks);
            ULONGLONG now = GetTickCount64();
            bindings.Update(*shared, !Read(shared->visible) && !Read(shared->screenOpen) &&
                                         GetForegroundWindow() == gameWindow &&
                                         !IsIconic(gameWindow));
            if (now - saveTime >= 750 && !bindings.Holding()) {
                std::string code = ExportSettings(*shared);
                if (code != savedSettings && SaveSettings(*shared))
                    savedSettings = std::move(code);
                saveTime = now;
            }
            if (now - sampleTime >= 700) {
                telemetry.Sample(*shared);
                sampleTime = now;
            }
            bool opened = Read(shared->visible) != 0 && Read(shared->ready) == 1 &&
                          GetForegroundWindow() == gameWindow && !IsIconic(gameWindow);
            if (inputOpen.exchange(opened) != opened) {
                if (!opened && !restored.load())
                    restoreRequested = true;
                PostMessageW(gameWindow, kWakeMessage, 0, 0);
            }
            if (Read(shared->ready) < 0)
                break;
            if (!Read(shared->ready) && now >= deadline) {
                wcscpy_s(shared->error,
                         L"No game frames received. Activate Minecraft and retry loading.");
                Write(shared->ready, -1);
                break;
            }
            clock.Wait(120);
        }
        bindings.Update(*shared, false);
        SaveSettings(*shared);
    } else {
        wcscpy_s(shared->error, L"Could not attach the game render hook.");
        Write(shared->ready, -1);
    }
    if (Read(shared->ready) < 0)
        Sleep(750);
    stopRendering = true;
    inputOpen = false;
    while (!renderer.Stopped()) {
        PostMessageW(gameWindow, kWakeMessage, 0, 0);
        Sleep(10);
    }
    if (renderHook)
        MH_DisableHook(swapAddress);
    if (vulkanHook)
        MH_DisableHook(vulkanAddress);
    while (IsWindow(gameWindow) && !FlushInput(gameWindow, 2000))
        Sleep(10);
    while (renderCallbacks.load(std::memory_order_acquire) != 0)
        Sleep(1);
    if (hookLibrary) {
        renderer.RemoveCaptureHook();
        if (swapAddress)
            MH_RemoveHook(swapAddress);
        if (vulkanAddress)
            MH_RemoveHook(vulkanAddress);
        MH_Uninitialize();
    }
    while (!DetachInput())
        Sleep(100);
    Write(shared->ready, 0);
    renderer.ReleaseEsp(telemetry.Environment());
    telemetry.Disconnect();
    if (oldDpi)
        SetThreadDpiAwarenessContext(oldDpi);
    UnmapViewOfFile(shared);
    shared = nullptr;
    CloseHandle(mapping);
    ReleaseMutex(singleton);
    CloseHandle(singleton);
    FreeLibraryAndExitThread(moduleHandle, 0);
}
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        leon::moduleHandle = instance;
        DisableThreadLibraryCalls(instance);
        HANDLE thread = CreateThread(nullptr, 0, leon::Worker, nullptr, 0, nullptr);
        if (!thread)
            return FALSE;
        CloseHandle(thread);
    }
    return TRUE;
}
