#include "settings.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <map>

namespace leon {
namespace {
constexpr wchar_t RegistryPath[] = L"Software\\LeonWare";
using Fields = std::map<unsigned, unsigned>;

uint32_t Checksum(std::string_view bytes) {
    uint32_t result = 0xFFFFFFFF;
    for (unsigned char byte : bytes) {
        result ^= byte;
        for (int bit = 0; bit < 8; ++bit)
            result = (result >> 1) ^ (0xEDB88320u & (0u - (result & 1)));
    }
    return ~result;
}
void Integer(std::string& data, unsigned value) {
    do {
        data.push_back(char((value & 127) | (value >= 128 ? 128 : 0)));
        value >>= 7;
    } while (value);
}
bool Integer(std::string_view data, size_t& offset, unsigned& value) {
    value = 0;
    for (unsigned shift = 0; shift < 35 && offset < data.size(); shift += 7) {
        unsigned byte = static_cast<unsigned char>(data[offset++]);
        if (shift == 28 && byte > 15)
            return false;
        value |= (byte & 127) << shift;
        if (!(byte & 128))
            return true;
    }
    return false;
}
Fields Values(const SharedState& state) {
    Fields fields{{1, unsigned(Read(state.espEnabled))},
                  {2, unsigned(Read(state.noDelayEnabled))},
                  {3, unsigned(Read(state.capture))},
                  {4, unsigned(Read(state.noSlowEnabled))},
                  {5, unsigned(Read(state.boatEnabled))},
                  {6, unsigned(Read(state.nameTagsEnabled))},
                  {30, unsigned(Read(state.boatMode))},
                  {31, unsigned(Read(state.boatHorizontal))},
                  {32, unsigned(Read(state.boatVertical))},
                  {33, unsigned(Read(state.boatHorizontalSpeed))},
                  {34, unsigned(Read(state.boatVerticalSpeed))},
                  {10, unsigned(Read(state.guiScale))},
                  {11, unsigned(Read(state.watermarkX) + 1)},
                  {12, unsigned(Read(state.watermarkY) + 1)},
                  {240, unsigned(Read(state.keybindsX) + 1)},
                  {241, unsigned(Read(state.keybindsY) + 1)},
                  {242, unsigned(Read(state.arrayListX) + 1)},
                  {243, unsigned(Read(state.arrayListY) + 1)},
                  {244, unsigned(Read(state.notificationsX) + 1)},
                  {245, unsigned(Read(state.notificationsY) + 1)}};
    for (unsigned index = 0; index < unsigned(ModuleId::Count); ++index) {
        fields[100 + index * 2] = Read(ModuleBinding(state, ModuleId(index)).key);
        fields[101 + index * 2] = Read(ModuleBinding(state, ModuleId(index)).mode);
        if (Read(ModuleBinding(state, ModuleId(index)).mode) == 1)
            fields[ModuleConfigIds[index]] = 0;
    }
    for (const auto& field : FeatureFields)
        fields[field.id] = unsigned(Read(state.features.*field.member));
    for (unsigned index = 0; index < unsigned(ModuleId::Count); ++index)
        if (Read(ModuleBinding(state, ModuleId(index)).mode) == 1)
            fields[ModuleConfigIds[index]] = 0;
    for (unsigned index = 0; index < 10; ++index)
        fields[400 + index] = Read(state.itemBindings[index].key);
    return fields;
}
bool Valid(unsigned id, unsigned value) {
    for (const auto& field : FeatureFields) {
        if (field.id != id)
            continue;
        if (id == 57 || id == 58 || id == 80 || id == 81)
            return value <= 255 && value != VK_RSHIFT;
        return value >= field.minimum && value <= field.maximum;
    }
    if (id >= 400 && id < 410)
        return value <= 255 && value != VK_RSHIFT;
    if (id >= 1 && id <= 6)
        return value <= 1;
    if (id >= 30 && id <= 32)
        return value <= 1;
    if (id == 33)
        return value >= 10 && value <= 1000;
    if (id == 34)
        return value >= 10 && value <= 500;
    if (id == 10)
        return value >= 75 && value <= 175;
    if (id == 11 || id == 12 || (id >= 240 && id <= 245))
        return value <= 100001;
    if (id >= 100 && id < 100 + unsigned(ModuleId::Count) * 2)
        return id % 2 ? value <= 1 : value < 256 && value != VK_RSHIFT;
    return true;
}
}

const char* ModuleName(ModuleId module) {
    constexpr const char* names[]{
        "ESP",          "NoDelay",     "OBS bypass",     "NoSlow",  "BoatAbuse",     "NameTags",
        "AutoSwap",     "AutoTotem",   "HitBox",         "MCF",     "ClickPearl",    "ElytraSwap",
        "ElytraRecast", "AimAssist",   "TriggerBot",     "Hud",     "NoInteract",    "Backtrack",
        "FakeLag",      "ShieldBreak", "NoFriendDamage", "Binds",   "InventoryMove", "GhostHand",
        "AspectRatio",  "FreeCam",             "FixHP",          "HitColor",        "AutoSprint"};
    static_assert(std::size(names) == unsigned(ModuleId::Count));
    return unsigned(module) < std::size(names) ? names[unsigned(module)] : "";
}
volatile LONG& ModuleValue(SharedState& state, ModuleId module) {
    switch (module) {
    case ModuleId::Esp:
        return state.espEnabled;
    case ModuleId::NoDelay:
        return state.noDelayEnabled;
    case ModuleId::NoSlow:
        return state.noSlowEnabled;
    case ModuleId::Boat:
        return state.boatEnabled;
    case ModuleId::NameTags:
        return state.nameTagsEnabled;
    case ModuleId::AutoSwap:
        return state.features.autoSwap;
    case ModuleId::AutoTotem:
        return state.features.autoTotem;
    case ModuleId::HitBox:
        return state.features.hitBox;
    case ModuleId::Mcf:
        return state.features.mcf;
    case ModuleId::ClickPearl:
        return state.features.clickPearl;
    case ModuleId::ElytraSwap:
        return state.features.elytraSwap;
    case ModuleId::ElytraRecast:
        return state.features.elytraRecast;
    case ModuleId::AimAssist:
        return state.features.aimAssist;
    case ModuleId::TriggerBot:
        return state.features.triggerBot;
    case ModuleId::Hud:
        return state.features.hud;
    case ModuleId::NoInteract:
        return state.features.noInteract;
    case ModuleId::Backtrack:
        return state.features.backtrack;
    case ModuleId::FakeLag:
        return state.features.fakeLag;
    case ModuleId::ShieldBreak:
        return state.features.shieldBreak;
    case ModuleId::NoFriendDamage:
        return state.features.noFriendDamage;
    case ModuleId::Binds:
        return state.features.binds;
    case ModuleId::InventoryMove:
        return state.features.inventoryMove;
    case ModuleId::GhostHand:
        return state.features.ghostHand;
    case ModuleId::AspectRatio:
        return state.features.aspectRatio;
    case ModuleId::FreeCam:
        return state.features.freeCam;
    case ModuleId::FixHP:
        return state.features.fixHP;
    case ModuleId::HitColor:
        return state.features.hitColor;
    case ModuleId::AutoSprint:
        return state.features.autoSprint;

    default:
        return state.capture;
    }
}
BindingState& ModuleBinding(SharedState& state, ModuleId module) {
    unsigned index = unsigned(module);
    return index < 3     ? state.bindings[index]
           : index < 6   ? state.extraBindings[index - 3]
           : index < 11  ? state.featureBindings[index - 6]
           : index < 13  ? state.flightBindings[index - 11]
           : index == 13 ? state.aimBinding
           : index == 14 ? state.triggerBinding
           : index == 15 ? state.hudBinding
           : index < 22  ? state.newBindings[index - 16]
                         : state.expansionBindings[index - 22];
}
const BindingState& ModuleBinding(const SharedState& state, ModuleId module) {
    unsigned index = unsigned(module);
    return index < 3     ? state.bindings[index]
           : index < 6   ? state.extraBindings[index - 3]
           : index < 11  ? state.featureBindings[index - 6]
           : index < 13  ? state.flightBindings[index - 11]
           : index == 13 ? state.aimBinding
           : index == 14 ? state.triggerBinding
           : index == 15 ? state.hudBinding
           : index < 22  ? state.newBindings[index - 16]
                         : state.expansionBindings[index - 22];
}
volatile LONG& ActionBinding(SharedState& state, unsigned index) {
    switch (index) {
    case 0:
        return state.features.swapFirstKey;
    case 1:
        return state.features.swapSecondKey;
    case 2:
        return state.features.friendKey;
    case 4:
        return state.features.elytraKey;
    case 5:
        return state.features.fireworkKey;
    default:
        return state.features.pearlKey;
    }
}
void Notify(SharedState& state, const std::string& message, LONG kind) {
    while (InterlockedCompareExchange(&state.notificationLock, 1, 0))
        YieldProcessor();
    unsigned sequence = unsigned(Read(state.notificationSequence));
    auto& entry = state.notificationHistory[sequence % 16];
    strncpy_s(entry.text, message.c_str(), _TRUNCATE);
    entry.kind = kind;
    strncpy_s(state.notification, message.c_str(), _TRUNCATE);
    InterlockedIncrement(&state.notificationSequence);
    Write(state.notificationLock, 0);
}
std::vector<NotificationMessage> ReadNotifications(SharedState& state, LONG& sequence) {
    std::vector<NotificationMessage> result;
    result.reserve(16);
    while (InterlockedCompareExchange(&state.notificationLock, 1, 0))
        YieldProcessor();
    unsigned end = unsigned(Read(state.notificationSequence));
    unsigned count = std::min(16u, end - unsigned(sequence));
    for (unsigned index = end - count; index != end; ++index)
        result.push_back(state.notificationHistory[index % 16]);
    sequence = LONG(end);
    Write(state.notificationLock, 0);
    return result;
}
std::string KeyName(int key) {
    if (!key)
        return "Не задано";
    switch (key) {
    case VK_LBUTTON:
        return "Мышь 1";
    case VK_RBUTTON:
        return "Мышь 2";
    case VK_MBUTTON:
        return "Мышь 3";
    case VK_XBUTTON1:
        return "Мышь 4";
    case VK_XBUTTON2:
        return "Мышь 5";
    }
    UINT scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
    if (key == VK_RCONTROL || key == VK_RMENU || key == VK_INSERT || key == VK_DELETE ||
        key == VK_HOME || key == VK_END || key == VK_PRIOR || key == VK_NEXT ||
        (key >= VK_LEFT && key <= VK_DOWN))
        scan |= 0x100;
    wchar_t name[64]{};
    if (GetKeyNameTextW(LONG(scan << 16), name, 64)) {
        int length = WideCharToMultiByte(CP_UTF8, 0, name, -1, nullptr, 0, nullptr, nullptr);
        std::string text(length, 0);
        WideCharToMultiByte(CP_UTF8, 0, name, -1, text.data(), length, nullptr, nullptr);
        text.pop_back();
        return text;
    }
    return std::to_string(key);
}
std::string ExportSettings(const SharedState& state) {
    std::string bytes(1, char(1));
    for (auto [id, value] : Values(state)) {
        std::string payload;
        Integer(payload, value);
        Integer(bytes, id);
        Integer(bytes, unsigned(payload.size()));
        bytes += payload;
    }
    for (unsigned index = 0; index < 4; ++index) {
        const char* text = index < 3 ? state.customItems[index] : state.friends;
        size_t capacity = index < 3 ? sizeof(state.customItems[index]) : sizeof(state.friends);
        size_t length = strnlen_s(text, capacity);
        Integer(bytes, 300 + index);
        Integer(bytes, unsigned(length));
        bytes.append(text, length);
    }
    for (unsigned index = 0; index < 10; ++index) {
        auto& binding = state.itemBindings[index];
        Integer(bytes, 410 + index);
        auto length = strnlen_s(binding.item, sizeof(binding.item));
        Integer(bytes, unsigned(length));
        bytes.append(binding.item, length);
    }
    uint32_t crc = Checksum(bytes);
    for (unsigned shift = 0; shift < 32; shift += 8)
        bytes.push_back(char(crc >> shift));
    std::string code = "2612";
    for (unsigned char byte : bytes) {
        code.push_back(char('0' + byte / 100));
        code.push_back(char('0' + byte / 10 % 10));
        code.push_back(char('0' + byte % 10));
    }
    return code;
}
bool ImportSettings(SharedState& state, std::string_view code, std::string& error) {
    auto fail = [&](const char* text) {
        error = text;
        return false;
    };
    if (code.size() < 19 || code.size() > 65536 || !code.starts_with("2612") ||
        (code.size() - 4) % 3)
        return fail("Некорректный код конфигурации");
    std::string bytes;
    for (size_t offset = 4; offset < code.size(); offset += 3) {
        unsigned value = 0;
        for (int index = 0; index < 3; ++index) {
            char digit = code[offset + index];
            if (digit < '0' || digit > '9')
                return fail("Код должен содержать только цифры");
            value = value * 10 + digit - '0';
        }
        if (value > 255)
            return fail("Некорректный код конфигурации");
        bytes.push_back(char(value));
    }
    if (bytes[0] != 1)
        return fail("Неподдерживаемая версия конфигурации");
    std::string_view payload(bytes.data(), bytes.size() - 4);
    uint32_t expected = 0;
    for (unsigned index = 0; index < 4; ++index)
        expected |= uint32_t(static_cast<unsigned char>(bytes[bytes.size() - 4 + index]))
                    << (index * 8);
    if (Checksum(payload) != expected)
        return fail("Код конфигурации повреждён");
    Fields fields = Values(SharedState{});
    Fields seen;
    std::string texts[4], boundItems[10];
    size_t offset = 1;
    while (offset < payload.size()) {
        unsigned id = 0, length = 0, value = 0;
        if (!Integer(payload, offset, id) || !Integer(payload, offset, length) ||
            length > payload.size() - offset || seen.contains(id))
            return fail("Некорректное поле конфигурации");
        seen[id] = 1;
        if (id >= 410 && id < 420) {
            auto text = payload.substr(offset, length);
            if (length >= sizeof(state.itemBindings[0].item) ||
                text.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_:./-") !=
                    std::string_view::npos)
                return fail("Некорректный предмет бинда");
            boundItems[id - 410] = text;
        } else if (id >= 300 && id <= 303) {
            size_t limit = id == 303 ? sizeof(state.friends) : sizeof(state.customItems[0]);
            auto text = payload.substr(offset, length);
            if (length >= limit || text.find('\0') != std::string_view::npos ||
                (!text.empty() && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(),
                                                       int(text.size()), nullptr, 0)))
                return fail("Некорректный текст конфигурации");
            texts[id - 300] = text;
        } else if (fields.contains(id)) {
            size_t valueOffset = 0;
            if (!Integer(payload.substr(offset, length), valueOffset, value) ||
                valueOffset != length || !Valid(id, value))
                return fail("Некорректное значение настройки");
            fields[id] = value;
        }
        offset += length;
    }
    if (fields[200] > fields[201] || fields[202] > fields[203] || fields[204] > fields[205] ||
        fields[206] > fields[207] || fields[215] > fields[216] || fields[289] > fields[290] ||
        fields[292] > fields[293])
        return fail("Нижняя граница скорости больше верхней");
    Write(state.espEnabled, fields[1]);
    Write(state.noDelayEnabled, fields[2]);
    Write(state.capture, fields[3]);
    Write(state.noSlowEnabled, fields[4]);
    Write(state.boatEnabled, fields[5]);
    Write(state.nameTagsEnabled, fields[6]);
    Write(state.boatMode, fields[30]);
    Write(state.boatHorizontal, fields[31]);
    Write(state.boatVertical, fields[32]);
    Write(state.boatHorizontalSpeed, fields[33]);
    Write(state.boatVerticalSpeed, fields[34]);
    Write(state.guiScale, fields[10]);
    Write(state.watermarkX, LONG(fields[11]) - 1);
    Write(state.watermarkY, LONG(fields[12]) - 1);
    Write(state.keybindsX, LONG(fields[240]) - 1);
    Write(state.keybindsY, LONG(fields[241]) - 1);
    Write(state.arrayListX, LONG(fields[242]) - 1);
    Write(state.arrayListY, LONG(fields[243]) - 1);
    Write(state.notificationsX, LONG(fields[244]) - 1);
    Write(state.notificationsY, LONG(fields[245]) - 1);
    Write(state.noDelayValue, 0);
    for (const auto& field : FeatureFields)
        Write(state.features.*field.member, fields[field.id]);
    for (unsigned index = 0; index < 3; ++index)
        strcpy_s(state.customItems[index], texts[index].c_str());
    strcpy_s(state.friends, texts[3].c_str());
    for (unsigned index = 0; index < unsigned(ModuleId::Count); ++index) {
        Write(ModuleBinding(state, ModuleId(index)).key, fields[100 + index * 2]);
        Write(ModuleBinding(state, ModuleId(index)).mode, fields[101 + index * 2]);
    }
    for (unsigned index = 0; index < 10; ++index) {
        strcpy_s(state.itemBindings[index].item, boundItems[index].c_str());
        Write(state.itemBindings[index].key, fields[400 + index]);
    }
    Write(state.itemBindRequest, 0);
    Write(state.itemBindPulses, 0);
    Write(state.bindingCapture, 0);
    InterlockedIncrement(&state.configRevision);
    error.clear();
    InterlockedIncrement(&state.configLoads);
    return true;
}
bool CopySettings(HWND owner, const SharedState& state) {
    if (!owner)
        owner = GetActiveWindow();
    std::string code = ExportSettings(state);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, code.size() + 1);
    if (!memory)
        return false;
    void* destination = GlobalLock(memory);
    if (!destination) {
        GlobalFree(memory);
        return false;
    }
    memcpy(destination, code.c_str(), code.size() + 1);
    GlobalUnlock(memory);
    bool copied = false;
    if (OpenClipboard(owner)) {
        if (EmptyClipboard())
            copied = SetClipboardData(CF_TEXT, memory) != nullptr;
        CloseClipboard();
    }
    if (!copied)
        GlobalFree(memory);
    return copied;
}
bool PasteSettings(HWND owner, SharedState& state, std::string& error) {
    if (!OpenClipboard(owner)) {
        error = "Буфер обмена занят";
        return false;
    }
    HANDLE handle = GetClipboardData(CF_UNICODETEXT);
    std::string text;
    if (handle) {
        auto* value = static_cast<const wchar_t*>(GlobalLock(handle));
        if (value) {
            size_t capacity = std::min<size_t>(GlobalSize(handle) / sizeof(wchar_t), 65537);
            for (size_t index = 0; index < capacity && value[index]; ++index)
                text.push_back(value[index] < 128 ? char(value[index]) : '?');
            GlobalUnlock(handle);
        }
    }
    CloseClipboard();
    return ImportSettings(state, text, error);
}
void LoadSettings(SharedState& state) {
    char buffer[65537]{};
    DWORD size = sizeof(buffer);
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\LeonWare", "Config", RRF_RT_REG_SZ, nullptr,
                     buffer, &size) == ERROR_SUCCESS) {
        std::string error;
        ImportSettings(state, buffer, error);
    }
}
bool SaveSettings(const SharedState& state) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, RegistryPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr,
                        &key, nullptr) != ERROR_SUCCESS)
        return false;
    std::string code = ExportSettings(state);
    LSTATUS result =
        RegSetValueExA(key, "Config", 0, REG_SZ, reinterpret_cast<const BYTE*>(code.c_str()),
                       DWORD(code.size() + 1));
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}
bool DeleteSavedSettings(std::wstring& error) {
    HKEY key = nullptr;
    LSTATUS status = RegOpenKeyExW(HKEY_CURRENT_USER, RegistryPath, 0,
                                   KEY_SET_VALUE | KEY_QUERY_VALUE | KEY_ENUMERATE_SUB_KEYS, &key);
    if (status == ERROR_FILE_NOT_FOUND) {
        error.clear();
        return true;
    }
    if (status != ERROR_SUCCESS) {
        error = L"Не удалось открыть настройки: " + ErrorText(status);
        return false;
    }
    status = RegDeleteValueW(key, L"Config");
    DWORD values = 0, children = 0;
    LSTATUS queried = RegQueryInfoKeyW(key, nullptr, nullptr, nullptr, &children, nullptr, nullptr,
                                       &values, nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND) {
        error = L"Не удалось удалить настройки: " + ErrorText(status);
        return false;
    }
    if (queried == ERROR_SUCCESS && values == 0 && children == 0) {
        status = RegDeleteKeyW(HKEY_CURRENT_USER, RegistryPath);
        if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND) {
            error = L"Не удалось удалить пустой раздел настроек: " + ErrorText(status);
            return false;
        }
    }
    error.clear();
    return true;
}
void BindingController::Update(SharedState& state, bool active) {
    LONG revision = Read(state.configRevision);
    bool changed = revision != revision_;
    revision_ = revision;
    for (unsigned index = 0; index < unsigned(ModuleId::Count); ++index) {
        auto& previous = keys_[index];
        auto& enabled = ModuleValue(state, ModuleId(index));
        LONG key = Read(ModuleBinding(state, ModuleId(index)).key);
        LONG mode = Read(ModuleBinding(state, ModuleId(index)).mode);
        if (previous.holding &&
            (!active || changed || previous.key != key || previous.mode != mode)) {
            if (!changed)
                Write(enabled, 0);
            previous.holding = false;
        }
        bool down = key > 0 && (GetAsyncKeyState(key) & 0x8000) != 0;
        if (active && !changed && key == previous.key && mode == previous.mode) {
            if (mode == 0 && down && !previous.down)
                Write(enabled, Read(enabled) ? 0 : 1);
            if (mode == 1) {
                Write(enabled, down ? 1 : 0);
                previous.holding = down;
            }
        }
        previous.down = down;
        previous.key = key;
        previous.mode = mode;
    }
}
bool CaptureBinding(SharedState& state, UINT message, WPARAM word, LPARAM value) {
    int target = int(Read(state.bindingCapture)) - 1;
    if (target < 0 || (target >= int(ModuleId::Count) + 6 && (target < 1000 || target >= 1010)))
        return false;
    int key = 0;
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && !(value & (1LL << 30))) {
        key = int(word);
        if (key == VK_SHIFT)
            key = MapVirtualKeyW(UINT((value >> 16) & 255), MAPVK_VSC_TO_VK_EX);
        if (key == VK_CONTROL)
            key = value & (1LL << 24) ? VK_RCONTROL : VK_LCONTROL;
        if (key == VK_MENU)
            key = value & (1LL << 24) ? VK_RMENU : VK_LMENU;
    }
    if (message == WM_LBUTTONDOWN)
        key = VK_LBUTTON;
    if (message == WM_RBUTTONDOWN)
        key = VK_RBUTTON;
    if (message == WM_MBUTTONDOWN)
        key = VK_MBUTTON;
    if (message == WM_XBUTTONDOWN)
        key = HIWORD(word) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
    if (!key)
        return false;
    if (key == VK_RSHIFT) {
        Write(state.bindingCapture, 0);
        return false;
    }
    if (key != VK_RSHIFT) {
        auto& destination =
            target >= 1000 ? state.itemBindings[target - 1000].key
            : target < int(ModuleId::Count)
                ? ModuleBinding(state, ModuleId(target)).key
                : ActionBinding(state, unsigned(target) - unsigned(ModuleId::Count));
        Write(destination, key == VK_ESCAPE ? 0 : key);
        Write(state.bindingCapture, 0);
        InterlockedIncrement(&state.configRevision);
    }
    return true;
}
bool BindingController::Holding() const {
    for (const auto& key : keys_)
        if (key.holding)
            return true;
    return false;
}
void CaptureItemUse(SharedState& state, UINT message, WPARAM word, LPARAM value) {
    int key = 0;
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && !(value & (1LL << 30))) {
        key = int(word);
        if (key == VK_SHIFT)
            key = MapVirtualKeyW(UINT((value >> 16) & 255), MAPVK_VSC_TO_VK_EX);
        if (key == VK_CONTROL)
            key = value & (1LL << 24) ? VK_RCONTROL : VK_LCONTROL;
        if (key == VK_MENU)
            key = value & (1LL << 24) ? VK_RMENU : VK_LMENU;
    }
    if (message == WM_LBUTTONDOWN)
        key = VK_LBUTTON;
    if (message == WM_RBUTTONDOWN)
        key = VK_RBUTTON;
    if (message == WM_MBUTTONDOWN)
        key = VK_MBUTTON;
    if (message == WM_XBUTTONDOWN)
        key = HIWORD(word) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
    if (key && key != VK_RSHIFT)
        for (unsigned index = 0; index < 10; ++index)
            if (Read(state.itemBindings[index].key) == key && state.itemBindings[index].item[0])
                InterlockedOr(&state.itemBindPulses, 1 << index);
}
}
