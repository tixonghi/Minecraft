#pragma once
#include "common.hpp"
#include "imgui.h"
#include <cwctype>
#include <map>
#include <utility>

namespace leon {
inline ImU32 NamePrefixColor(unsigned color) {
    return IM_COL32((color >> 16) & 255, (color >> 8) & 255, color & 255, 255);
}
inline std::string NamePrefixUtf8(std::wstring_view text) {
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr,
                                   nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), result.data(), size, nullptr,
                        nullptr);
    return result;
}
inline std::string ParseNamePrefix(std::wstring text, ImU32& color,
                                   std::vector<std::pair<std::string, ImU32>>& runs) {
    constexpr unsigned colors[]{0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA,
                                0xFFAA00, 0xAAAAAA, 0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
                                0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF};
    constexpr wchar_t digits[] = L"0123456789abcdef";
    const std::wstring caps = L"ᴀʙᴄᴅᴇғꜰɢʜɪᴊᴋʟᴍɴᴏᴘǫʀꜱᴛᴜᴠᴡʏᴢ";
    const std::wstring letters = L"ABCDEFFGHIJKLMNOPQRSTUVWYZ";
    static const std::map<wchar_t, std::pair<const wchar_t*, unsigned>> symbols{
        {L'ꕗ', {L"SPONSOR", 14}},  {L'ꕘ', {L"SPONSOR", 14}}, {L'ꔗ', {L"MODER", 9}},
        {L'ꔥ', {L"ST.MODER", 9}},  {L'ꔡ', {L"MODER+", 13}},  {L'ꔀ', {L"PLAYER", 7}},
        {L'ꔉ', {L"HELPER", 14}},   {L'ꕆ', {L"PEGAS", 14}},   {L'ꔸ', {L"GOD", 14}},
        {L'ꔳ', {L"ML.ADMIN", 11}}, {L'ꔅ', {L"YT", 12}},      {L'ꔂ', {L"D.MODER", 9}},
        {L'ꕠ', {L"D.HELPER", 14}}, {L'ꕄ', {L"VAMPIRE", 12}}, {L'ꔖ', {L"OVERLORD", 11}},
        {L'ꕈ', {L"COBRA", 10}},    {L'ꔨ', {L"DRAGON", 13}},  {L'ꔤ', {L"IMPERATOR", 12}},
        {L'ꔠ', {L"MAGISTER", 6}},  {L'ꔄ', {L"HERO", 9}},     {L'ꔒ', {L"AVENGER", 10}},
        {L'ꕒ', {L"RABBIT", 15}},   {L'ꔈ', {L"TITAN", 14}},   {L'ꕀ', {L"HYDRA", 2}},
        {L'ꔶ', {L"TIGER", 6}},     {L'ꔲ', {L"BULL", 5}},     {L'ꕖ', {L"BUNNY", 0}},
        {L'ꕁ', {L"GOD", 6}},       {L'ꕅ', {L"VAMPIRE", 12}}, {L'ꕉ', {L"PEGAS", 14}}};
    std::wstring result;
    std::vector<ImU32> colorsByCharacter;
    auto append = [&](std::wstring_view value) {
        result += value;
        colorsByCharacter.insert(colorsByCharacter.end(), value.size(), color);
    };
    runs.clear();
    bool explicitColor = false;
    for (size_t index = 0; index < text.size(); ++index) {
        wchar_t ch = text[index];
        if ((ch == L'&' || ch == L'§') && index + 1 < text.size()) {
            wchar_t code = wchar_t(towlower(text[index + 1]));
            const wchar_t* digit = std::wcschr(digits, code);
            if (digit && code) {
                color = NamePrefixColor(colors[digit - digits]);
                explicitColor = true;
                ++index;
                continue;
            }
            if (code == L'#' && index + 7 < text.size()) {
                std::wstring hex = text.substr(index + 2, 6);
                if (hex.find_first_not_of(L"0123456789abcdefABCDEF") == std::wstring::npos) {
                    color = NamePrefixColor(std::stoul(hex, nullptr, 16));
                    explicitColor = true;
                    index += 7;
                    continue;
                }
            }
            if (code == L'x' && index + 13 < text.size()) {
                std::wstring hex;
                for (size_t part = 0; part < 6; ++part) {
                    if (text[index + 2 + part * 2] != ch)
                        break;
                    hex += text[index + 3 + part * 2];
                }
                if (hex.size() == 6 &&
                    hex.find_first_not_of(L"0123456789abcdefABCDEF") == std::wstring::npos) {
                    color = NamePrefixColor(std::stoul(hex, nullptr, 16));
                    explicitColor = true;
                    index += 13;
                    continue;
                }
            }
            if (code == L'r') {
                color = IM_COL32(230, 230, 230, 255);
                explicitColor = false;
                ++index;
                continue;
            }
            if (std::wcschr(L"klmno", code) && code) {
                ++index;
                continue;
            }
        }
        auto symbol = symbols.find(ch);
        if (symbol != symbols.end()) {
            if (!explicitColor && color == IM_COL32(230, 230, 230, 255))
                color = NamePrefixColor(colors[symbol->second.second]);
            append(symbol->second.first);
            continue;
        }
        size_t letter = caps.find(ch);
        if (letter != std::wstring::npos)
            ch = letters[letter];
        if (ch == L'◆')
            ch = L'@';
        if (ch == L'┃')
            ch = L'|';
        if (ch < 32 || ch == 0x00AD || ch == 0xFEFF || ch == 0x2800 || ch == 0x3164 ||
            ch == 0xFFA0 || ch == 0x115F || ch == 0x1160 || (ch >= 0xE000 && ch <= 0xF8FF))
            continue;
        if (ch == 0xA0 || (ch >= 0x2000 && ch <= 0x200F) || (ch >= 0x2028 && ch <= 0x202F) ||
            (ch >= 0x205F && ch <= 0x206F) || ch == 0x3000)
            ch = L' ';
        append(std::wstring_view(&ch, 1));
    }
    size_t first = result.find_first_not_of(L" "), last = result.find_last_not_of(L" ");
    if (first == std::wstring::npos)
        return {};
    for (size_t begin = first; begin <= last;) {
        size_t end = begin + 1;
        while (end <= last && colorsByCharacter[end] == colorsByCharacter[begin])
            ++end;
        runs.emplace_back(NamePrefixUtf8(result.substr(begin, end - begin)),
                          colorsByCharacter[begin]);
        begin = end;
    }
    return NamePrefixUtf8(result.substr(first, last - first + 1));
}
}
