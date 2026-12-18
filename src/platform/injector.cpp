#include "injector.hpp"
#include "resources.hpp"
#include <tlhelp32.h>

namespace leon {
StateView::StateView(DWORD pid) {
    mapping = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, MappingName(pid).c_str());
    if (mapping)
        state = static_cast<SharedState*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0));
    if (state && (state->magic != kMagic || state->version != 1)) {
        UnmapViewOfFile(state);
        state = nullptr;
    }
}
StateView::~StateView() {
    if (state)
        UnmapViewOfFile(state);
    if (mapping)
        CloseHandle(mapping);
}
static uintptr_t ModuleBase(DWORD pid, const wchar_t* name, std::wstring* path = nullptr) {
    HANDLE snapshot = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 8; ++attempt) {
        snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snapshot != INVALID_HANDLE_VALUE || GetLastError() != ERROR_BAD_LENGTH)
            break;
        Sleep(5);
    }
    if (snapshot == INVALID_HANDLE_VALUE)
        return 0;
    uintptr_t result = 0;
    MODULEENTRY32W entry{sizeof(entry)};
    if (Module32FirstW(snapshot, &entry))
        do {
            if (_wcsicmp(entry.szModule, name) == 0) {
                result = reinterpret_cast<uintptr_t>(entry.modBaseAddr);
                if (path)
                    *path = entry.szExePath;
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    CloseHandle(snapshot);
    return result;
}
bool IsModuleLoaded(DWORD pid, const wchar_t* name) {
    return ModuleBase(pid, name) != 0;
}
bool Inject(DWORD pid, std::wstring& error) {
    std::wstring path;
    if (!ExtractRuntime(path, error))
        return false;
    std::wstring loadedPath;
    if (ModuleBase(pid, L"Leon.Internal.dll", &loadedPath)) {
        if (_wcsicmp(loadedPath.c_str(), path.c_str()) == 0) {
            StateView view(pid);
            if (view.state && Read(view.state->ready) == 1) {
                Write(view.state->visible, 1);
                return true;
            }
            error = L"The previous mod instance is still finishing cleanup.";
            return false;
        }
        if (!Unload(pid, error))
            return false;
    }
    HANDLE process =
        OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_LIMITED_INFORMATION |
                        PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ | SYNCHRONIZE,
                    FALSE, pid);
    if (!process) {
        error = ErrorText();
        return false;
    }
    USHORT machine = 0, native = 0;
    if (!IsWow64Process2(process, &machine, &native) || machine != IMAGE_FILE_MACHINE_UNKNOWN ||
        native != IMAGE_FILE_MACHINE_AMD64) {
        error = L"Only a native Windows x64 Minecraft process is supported.";
        CloseHandle(process);
        return false;
    }
    auto load = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HMODULE owner = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(load), &owner);
    wchar_t ownerPath[MAX_PATH]{};
    GetModuleFileNameW(owner, ownerPath, MAX_PATH);
    const wchar_t* file = wcsrchr(ownerPath, L'\\');
    file = file ? file + 1 : ownerPath;
    uintptr_t remoteBase = ModuleBase(pid, file);
    if (!remoteBase || !load || !owner) {
        error = L"Could not resolve the target loader.";
        CloseHandle(process);
        return false;
    }
    auto remoteLoad = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        remoteBase + reinterpret_cast<uintptr_t>(load) - reinterpret_cast<uintptr_t>(owner));
    SIZE_T size = (path.size() + 1) * sizeof(wchar_t), written = 0;
    void* remote = VirtualAllocEx(process, nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!remote || !WriteProcessMemory(process, remote, path.c_str(), size, &written) ||
        written != size) {
        error = ErrorText();
        if (remote)
            VirtualFreeEx(process, remote, 0, MEM_RELEASE);
        CloseHandle(process);
        return false;
    }
    HANDLE thread = CreateRemoteThread(process, nullptr, 0, remoteLoad, remote, 0, nullptr);
    if (!thread) {
        error = ErrorText();
        VirtualFreeEx(process, remote, 0, MEM_RELEASE);
        CloseHandle(process);
        return false;
    }
    DWORD wait = WaitForSingleObject(thread, 15000);
    if (wait != WAIT_OBJECT_0) {
        error = L"The target loader has not finished. Its argument remains allocated until it "
                L"finishes or the game exits.";
        CloseHandle(thread);
        CloseHandle(process);
        return false;
    }
    VirtualFreeEx(process, remote, 0, MEM_RELEASE);
    CloseHandle(thread);
    CloseHandle(process);
    ULONGLONG deadline = GetTickCount64() + 15000;
    while (GetTickCount64() < deadline) {
        StateView view(pid);
        if (view.state) {
            if (Read(view.state->ready) == 1)
                return true;
            if (Read(view.state->ready) < 0) {
                error = view.state->error;
                return false;
            }
        }
        Sleep(30);
    }
    error = L"DLL loaded, but the menu has not reported ready.";
    return false;
}
bool Unload(DWORD pid, std::wstring& error) {
    {
        StateView view(pid);
        if (!view.state) {
            error = L"No running Leon instance in this process.";
            return false;
        }
        Write(view.state->unload, 1);
    }
    ULONGLONG deadline = GetTickCount64() + 10000;
    while (GetTickCount64() < deadline) {
        if (!IsModuleLoaded(pid, L"Leon.Internal.dll"))
            return true;
        Sleep(30);
    }
    StateView view(pid);
    error = view.state && view.state->error[0]
                ? view.state->error
                : L"The game input thread has not finished cleanup. Unload remains pending.";
    return false;
}
}
