#pragma once
#include "common.hpp"
#include <span>

namespace leon {
constexpr int kFontResource = 101;
constexpr int kPayloadResource = 102;
constexpr int kNoticesResource = 103;
constexpr int kLoaderFontResource = 104;
constexpr int kMenuFontResource = 105;
constexpr int kItemAtlasResource = 106;
constexpr int kItemIndexResource = 107;
constexpr int kNameFontResource = 108;
constexpr int kBridgeResource = 109;
constexpr int kIconFontResource = 110;
std::span<const unsigned char> ResourceBytes(HMODULE module, int id);
bool ExtractRuntime(std::wstring& path, std::wstring& error);
}
