#include "app_reset.hpp"
#include "injector.hpp"
#include "settings.hpp"
#include <memory>
#include <tlhelp32.h>

namespace leon {
namespace {
using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;
}
bool ResetInstances(const std::vector<DWORD>& processes, std::wstring& error) {
    std::vector<std::pair<DWORD, Handle>> pending;
    for (DWORD pid : processes) {
        StateView view(pid);
        if (!view.state)
            continue;
        auto name = L"Local\\Leon.Instance." + std::to_wstring(pid);
        Handle mutex(OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE, FALSE, name.c_str()),
                     CloseHandle);
        if (!mutex) {
            DWORD status = GetLastError();
            if (status == ERROR_FILE_NOT_FOUND && Read(view.state->ready) == 0)
                continue;
            error = L"Не удалось подготовить выгрузку из процесса " + std::to_wstring(pid) + L": " +
                    ErrorText(status);
            return false;
        }
        Write(view.state->unload, 1);
        pending.emplace_back(pid, std::move(mutex));
    }
    ULONGLONG deadline = GetTickCount64() + 10000;
    for (auto& [pid, mutex] : pending) {
        ULONGLONG now = GetTickCount64();
        DWORD status = WaitForSingleObject(mutex.get(), now < deadline ? DWORD(deadline - now) : 0);
        if (status != WAIT_OBJECT_0 && status != WAIT_ABANDONED) {
            error = status == WAIT_TIMEOUT
                        ? L"Игра ещё завершает выгрузку. Настройки сохранены; повторите сброс."
                        : L"Ошибка ожидания выгрузки: " + ErrorText();
            return false;
        }
        if (!ReleaseMutex(mutex.get())) {
            error = L"Ошибка завершения выгрузки: " + ErrorText();
            return false;
        }
        while (IsModuleLoaded(pid, L"Leon.Internal.dll")) {
            if (GetTickCount64() >= deadline) {
                error = L"Модуль ещё загружен. Настройки сохранены; повторите сброс.";
                return false;
            }
            Sleep(10);
        }
    }
    return DeleteSavedSettings(error);
}
bool ResetApplication(std::wstring& error) {
    HANDLE raw = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (raw == INVALID_HANDLE_VALUE) {
        error = L"Не удалось проверить запущенные экземпляры: " + ErrorText();
        return false;
    }
    Handle snapshot(raw, CloseHandle);
    PROCESSENTRY32W process{sizeof(process)};
    std::vector<DWORD> processes;
    if (Process32FirstW(snapshot.get(), &process)) {
        do {
            StateView view(process.th32ProcessID);
            if (view.state)
                processes.push_back(process.th32ProcessID);
        } while (Process32NextW(snapshot.get(), &process));
    }
    DWORD status = GetLastError();
    if (status != ERROR_NO_MORE_FILES) {
        error = L"Не удалось проверить запущенные экземпляры: " + ErrorText(status);
        return false;
    }
    return ResetInstances(processes, error);
}
}
