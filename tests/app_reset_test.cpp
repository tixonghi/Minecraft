#include "app_reset.hpp"
#include "settings.hpp"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <future>
#include <new>
#include <thread>

using namespace leon;
int main() {
    auto path = L"Software\\LeonWare.ResetTest." + std::to_wstring(GetCurrentProcessId()) + L"." +
                std::to_wstring(GetTickCount64());
    HKEY temporary = nullptr;
    assert(RegCreateKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr,
                           &temporary, nullptr) == ERROR_SUCCESS);
    assert(RegOverridePredefKey(HKEY_CURRENT_USER, temporary) == ERROR_SUCCESS);
    SharedState initial;
    initial.guiScale = 150;
    assert(SaveSettings(initial));
    HKEY configured = nullptr;
    assert(RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\LeonWare", 0, KEY_ALL_ACCESS,
                         &configured) == ERROR_SUCCESS);
    DWORD keep = 42;
    assert(RegSetValueExW(configured, L"Keep", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&keep),
                          sizeof(keep)) == ERROR_SUCCESS);
    RegCloseKey(configured);
    std::wstring error;
    assert(DeleteSavedSettings(error));
    assert(RegGetValueW(HKEY_CURRENT_USER, L"Software\\LeonWare", L"Config", RRF_RT_ANY, nullptr,
                        nullptr, nullptr) == ERROR_FILE_NOT_FOUND);
    DWORD size = sizeof(keep), kept = 0;
    assert(RegGetValueW(HKEY_CURRENT_USER, L"Software\\LeonWare", L"Keep", RRF_RT_REG_DWORD,
                        nullptr, &kept, &size) == ERROR_SUCCESS &&
           kept == 42);
    assert(RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\LeonWare", 0, KEY_SET_VALUE, &configured) ==
           ERROR_SUCCESS);
    assert(RegDeleteValueW(configured, L"Keep") == ERROR_SUCCESS);
    RegCloseKey(configured);
    assert(DeleteSavedSettings(error));
    assert(DeleteSavedSettings(error));
    DWORD pid = GetCurrentProcessId();
    HANDLE mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                                        sizeof(SharedState), MappingName(pid).c_str());
    assert(mapping && GetLastError() != ERROR_ALREADY_EXISTS);
    void* memory = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState));
    assert(memory);
    auto* state = new (memory) SharedState;
    Write(state->ready, 1);
    std::promise<void> started;
    auto waiting = started.get_future();
    std::atomic<bool> saved = false;
    std::thread runtime([&] {
        auto name = L"Local\\Leon.Instance." + std::to_wstring(pid);
        HANDLE mutex = CreateMutexW(nullptr, TRUE, name.c_str());
        assert(mutex && GetLastError() != ERROR_ALREADY_EXISTS);
        started.set_value();
        while (!Read(state->unload))
            Sleep(1);
        Sleep(50);
        saved = SaveSettings(*state);
        Write(state->ready, 0);
        assert(ReleaseMutex(mutex));
        CloseHandle(mutex);
    });
    waiting.wait();
    bool reset = ResetInstances({pid}, error);
    runtime.join();
    assert(reset && saved && error.empty());
    assert(RegGetValueW(HKEY_CURRENT_USER, L"Software\\LeonWare", L"Config", RRF_RT_ANY, nullptr,
                        nullptr, nullptr) == ERROR_FILE_NOT_FOUND);
    assert(SaveSettings(initial));
    Write(state->ready, 1);
    assert(!ResetInstances({pid}, error));
    assert(!error.empty());
    assert(RegGetValueW(HKEY_CURRENT_USER, L"Software\\LeonWare", L"Config", RRF_RT_REG_SZ, nullptr,
                        nullptr, nullptr) == ERROR_SUCCESS);
    Write(state->ready, 0);
    assert(DeleteSavedSettings(error));
    state->~SharedState();
    UnmapViewOfFile(memory);
    CloseHandle(mapping);
    assert(RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS);
    RegCloseKey(temporary);
    assert(RegDeleteTreeW(HKEY_CURRENT_USER, path.c_str()) == ERROR_SUCCESS);
    std::printf("App reset: scoped settings deletion, unload-before-delete and failure "
                "preservation passed\n");
}
