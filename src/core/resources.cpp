#include "resources.hpp"
#include <bcrypt.h>
#include <filesystem>
#include <fstream>

namespace leon {
std::span<const unsigned char> ResourceBytes(HMODULE module, int id) {
    HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (!resource)
        return {};
    HGLOBAL loaded = LoadResource(module, resource);
    auto* bytes = static_cast<const unsigned char*>(LockResource(loaded));
    return {bytes, bytes ? SizeofResource(module, resource) : 0};
}
static bool Matches(const std::filesystem::path& path, std::span<const unsigned char> bytes) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() != std::streamoff(bytes.size()))
        return false;
    file.seekg(0);
    std::vector<unsigned char> contents(bytes.size());
    return file.read(reinterpret_cast<char*>(contents.data()), contents.size()) &&
           std::equal(contents.begin(), contents.end(), bytes.begin());
}
bool ExtractRuntime(std::wstring& path, std::wstring& error) {
    auto bytes = ResourceBytes(GetModuleHandleW(nullptr), kPayloadResource);
    if (bytes.empty()) {
        error = L"The embedded runtime is missing. Rebuild LeonWare.exe.";
        return false;
    }
    unsigned char digest[32]{};
    if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, const_cast<PUCHAR>(bytes.data()),
                   ULONG(bytes.size()), digest, sizeof(digest)) < 0) {
        error = L"Could not verify the embedded runtime.";
        return false;
    }
    constexpr wchar_t digits[] = L"0123456789abcdef";
    std::wstring hash;
    for (unsigned char value : digest) {
        hash += digits[value >> 4];
        hash += digits[value & 15];
    }
    wchar_t temporary[32768]{};
    if (!GetTempPathW(32768, temporary)) {
        error = ErrorText();
        return false;
    }
    auto directory = std::filesystem::path(temporary) / L"LeonWare" / hash;
    std::error_code failure;
    std::filesystem::create_directories(directory, failure);
    if (failure) {
        error = L"Could not create the temporary runtime directory.";
        return false;
    }
    auto destination = directory / L"Leon.Internal.dll";
    path = destination.wstring();
    if (Matches(destination, bytes))
        return true;
    auto staging = directory / (std::to_wstring(GetCurrentProcessId()) + L".tmp");
    {
        std::ofstream file(staging, std::ios::binary | std::ios::trunc);
        if (!file.write(reinterpret_cast<const char*>(bytes.data()), bytes.size())) {
            error = L"Could not unpack the embedded runtime.";
            return false;
        }
    }
    bool moved = MoveFileExW(staging.c_str(), destination.c_str(),
                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    DWORD code = GetLastError();
    std::filesystem::remove(staging, failure);
    if (!moved && !Matches(destination, bytes)) {
        error = ErrorText(code);
        return false;
    }
    return true;
}
}
