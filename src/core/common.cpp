#include "common.hpp"
#include <algorithm>
#include <tlhelp32.h>

namespace leon {
std::wstring ExecutableDirectory() {
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr, path, 32768);
    std::wstring value(path);
    return value.substr(0, value.find_last_of(L"\\/"));
}
std::wstring ErrorText(DWORD code) {
    wchar_t* buffer = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                       FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, reinterpret_cast<wchar_t*>(&buffer), 0, nullptr);
    std::wstring result = buffer ? buffer : L"Unknown Windows error";
    if (buffer)
        LocalFree(buffer);
    while (!result.empty() && (result.back() == L'\n' || result.back() == L'\r'))
        result.pop_back();
    return result + L" (" + std::to_wstring(code) + L")";
}
void Log(const std::wstring& message) {
    OutputDebugStringW((L"[LeonWare] " + message + L"\n").c_str());
}
std::vector<Target> FindTargets(bool test) {
    struct Search {
        std::vector<Target> targets;
        bool test;
    } search{{}, test};
    EnumWindows(
        [](HWND window, LPARAM parameter) -> BOOL {
            auto& s = *reinterpret_cast<Search*>(parameter);
            if (!IsWindowVisible(window) || GetWindow(window, GW_OWNER))
                return TRUE;
            wchar_t cls[128]{};
            GetClassNameW(window, cls, 128);
            bool testWindow = s.test && wcscmp(cls, L"Leon.TestHost") == 0;
            if (wcscmp(cls, L"GLFW30") != 0 && !testWindow)
                return TRUE;
            DWORD pid = 0;
            GetWindowThreadProcessId(window, &pid);
            HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!process)
                return TRUE;
            wchar_t path[32768]{};
            DWORD size = 32768;
            bool queried = QueryFullProcessImageNameW(process, 0, path, &size) != FALSE;
            CloseHandle(process);
            if (!queried)
                return TRUE;
            std::wstring exe(path);
            auto split = exe.find_last_of(L"\\/");
            if (split != std::wstring::npos)
                exe = exe.substr(split + 1);
            if (!testWindow && _wcsicmp(exe.c_str(), L"javaw.exe") &&
                _wcsicmp(exe.c_str(), L"java.exe"))
                return TRUE;
            wchar_t title[512]{};
            GetWindowTextW(window, title, 512);
            if (!testWindow && std::wstring(title).find(L"Minecraft") == std::wstring::npos)
                return TRUE;
            s.targets.push_back({pid, window, title});
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&search));
    return search.targets;
}
}
