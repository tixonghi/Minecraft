#include "name_tags.hpp"
#include "name_prefix.hpp"
#include "resources.hpp"
#include "widgets.hpp"
#include <GL/gl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <sstream>
#include <wincodec.h>

namespace leon {
namespace {
std::wstring JavaString(JNIEnv* env, jstring value) {
    if (!value)
        return {};
    const jchar* text = env->GetStringChars(value, nullptr);
    if (!text)
        return {};
    std::wstring result(reinterpret_cast<const wchar_t*>(text), env->GetStringLength(value));
    env->ReleaseStringChars(value, text);
    return result;
}
std::string Utf8(std::wstring_view text) {
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr,
                                   nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), result.data(), size, nullptr,
                        nullptr);
    return result;
}
ImU32 Rgb(unsigned color) {
    return IM_COL32((color >> 16) & 255, (color >> 8) & 255, color & 255, 255);
}
std::string Enchantment(std::string value) {
    size_t separator = value.find(':');
    std::string id = value.substr(0, separator);
    static const std::map<std::string, std::string> labels{{"protection", "Prot"},
                                                           {"fire_protection", "Fire"},
                                                           {"blast_protection", "Blast"},
                                                           {"projectile_protection", "Proj"},
                                                           {"feather_falling", "Fall"},
                                                           {"unbreaking", "Unb"},
                                                           {"mending", "Mend"},
                                                           {"sharpness", "Sharp"},
                                                           {"smite", "Smite"},
                                                           {"knockback", "Knock"},
                                                           {"fire_aspect", "Fire"},
                                                           {"looting", "Loot"},
                                                           {"efficiency", "Eff"},
                                                           {"fortune", "Fort"},
                                                           {"silk_touch", "Silk"},
                                                           {"thorns", "Thorn"},
                                                           {"power", "Power"},
                                                           {"punch", "Punch"},
                                                           {"infinity", "Inf"},
                                                           {"flame", "Flame"},
                                                           {"respiration", "Resp"},
                                                           {"aqua_affinity", "Aqua"},
                                                           {"depth_strider", "Depth"},
                                                           {"soul_speed", "Soul"},
                                                           {"swift_sneak", "Sneak"},
                                                           {"vanishing_curse", "Vanish"},
                                                           {"binding_curse", "Bind"}};
    auto found = labels.find(id);
    std::string label = found == labels.end() ? id.substr(0, 4) : found->second;
    return label + (separator == std::string::npos ? "" : value.substr(separator + 1));
}
ImU32 Alpha(ImU32 color, float opacity) {
    return (color & ~IM_COL32_A_MASK) |
           (ImU32(255 * std::clamp(opacity, 0.f, 1.f)) << IM_COL32_A_SHIFT);
}
}
bool NameTags::LoadAtlas(HMODULE module) {
    auto bytes = ResourceBytes(module, kItemAtlasResource);
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HRESULT status = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&factory));
    if (SUCCEEDED(status))
        status = factory->CreateStream(&stream);
    if (SUCCEEDED(status))
        status = stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()), DWORD(bytes.size()));
    if (SUCCEEDED(status))
        status = factory->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad,
                                                  &decoder);
    if (SUCCEEDED(status))
        status = decoder->GetFrame(0, &frame);
    if (SUCCEEDED(status))
        status = factory->CreateFormatConverter(&converter);
    if (SUCCEEDED(status))
        status = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
                                       nullptr, 0, WICBitmapPaletteTypeCustom);
    UINT width = 0, height = 0;
    if (SUCCEEDED(status))
        status = converter->GetSize(&width, &height);
    std::vector<unsigned char> pixels(size_t(width) * height * 4);
    if (SUCCEEDED(status))
        status = converter->CopyPixels(nullptr, width * 4, UINT(pixels.size()), pixels.data());
    if (converter)
        converter->Release();
    if (frame)
        frame->Release();
    if (decoder)
        decoder->Release();
    if (stream)
        stream->Release();
    if (factory)
        factory->Release();
    if (SUCCEEDED(com))
        CoUninitialize();
    atlasError_ = status;
    if (FAILED(status))
        return false;
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 pixels.data());
    auto index = ResourceBytes(module, kItemIndexResource);
    std::istringstream input(
        std::string(reinterpret_cast<const char*>(index.data()), index.size()));
    unsigned atlasWidth = 0, atlasHeight = 0, x = 0, y = 0;
    input >> atlasWidth >> atlasHeight;
    std::string name;
    while (input >> name >> x >> y) {
        unsigned left = 16, top = 16, right = 0, bottom = 0;
        for (unsigned row = 0; row < 16; ++row)
            for (unsigned column = 0; column < 16; ++column)
                if (pixels[((y + row) * width + x + column) * 4 + 3] > 8) {
                    left = std::min(left, column);
                    top = std::min(top, row);
                    right = std::max(right, column + 1);
                    bottom = std::max(bottom, row + 1);
                }
        if (left >= right || top >= bottom) {
            left = top = 0;
            right = bottom = 16;
        }
        icons_[name] = {{float(x + left) / atlasWidth, float(y + top) / atlasHeight},
                        {float(x + right) / atlasWidth, float(y + bottom) / atlasHeight},
                        float(right - left) * 22 / 16,
                        float(bottom - top) * 22 / 16};
    }
    return texture_ != 0;
}
void NameTags::Initialize(HMODULE module, GameBridge* bridge, ImFont* font) {
    bridge_ = bridge;
    font_ = font;
    LoadAtlas(module);
}
void NameTags::Begin(SharedState& state) {
    state_ = &state;
    Write(state.nameTagIcons, LONG(icons_.size()));
    Write(state.nameTagAtlasError, atlasError_);
    opacity_ = Animate(
        opacity_, Read(state.nameTagsEnabled) && bridge_ && bridge_->Ready() ? 1.f : 0.f, 18.f);
    Write(state.nameTagsDrawn, 0);
    ULONGLONG now = GetTickCount64();
    std::erase_if(tags_, [&](const auto& pair) { return now - pair.second.seen > 2000; });
}
void NameTags::Sample(JNIEnv* env, jobject player, Tag& tag) {
    jobjectArray data = bridge_->Describe(env, player);
    if (!data || env->ExceptionCheck())
        return;
    jsize length = env->GetArrayLength(data);
    std::vector<std::wstring> values;
    for (jsize index = 0; index < length; ++index) {
        auto text = static_cast<jstring>(env->GetObjectArrayElement(data, index));
        values.push_back(JavaString(env, text));
        env->DeleteLocalRef(text);
    }
    env->DeleteLocalRef(data);
    if (values.size() < 4)
        return;
    long color = std::wcstol(values[1].c_str(), nullptr, 10);
    tag.color = color < 0 ? IM_COL32(230, 230, 230, 255) : Rgb(unsigned(color));
    tag.prefix = ParseNamePrefix(values[0], tag.color, tag.prefixRuns);
    tag.name = Utf8(values[2]);
    tag.health = Utf8(values[3]);
    if (tag.health.ends_with(".0"))
        tag.health.resize(tag.health.size() - 2);
    tag.items.clear();
    for (size_t index = 4; index + 2 < values.size(); index += 3) {
        Item item;
        item.id = Utf8(values[index]);
        item.count = int(std::wcstol(values[index + 1].c_str(), nullptr, 10));
        std::istringstream enchantments(Utf8(values[index + 2]));
        std::string enchantment;
        while (std::getline(enchantments, enchantment))
            item.enchantments.push_back(Enchantment(enchantment));
        std::sort(item.enchantments.begin(), item.enchantments.end());
        tag.items.push_back(std::move(item));
    }
    tag.sampled = GetTickCount64();
}
bool NameTags::DrawItem(const std::string& text, ImVec2 anchor, ImVec2 frame,
                        std::vector<ImVec4>& occupied) {
    if (!Visible() || !font_ || text.empty())
        return false;
    float scale = GetDpiForSystem() / 96.f;
    float previousScale = ImGui::GetStyle().FontScaleDpi;
    ImGui::GetStyle().FontScaleDpi = 1.f;
    ImGui::PushFont(font_, 14 * scale);
    auto measured = ImGui::CalcTextSize(text.c_str());
    float width = measured.x + 16 * scale;
    float height = measured.y + 10 * scale;
    float left = std::clamp(anchor.x - width * .5f, 2.f, std::max(2.f, frame.x - width - 2));
    float top = std::max(2.f, anchor.y - height - 5 * scale);
    ImVec4 bounds{left, top, left + width, top + height};
    bool overlap = std::any_of(occupied.begin(), occupied.end(), [&](ImVec4 other) {
        return bounds.x < other.z + 3 * scale && bounds.z > other.x - 3 * scale &&
               bounds.y < other.w + 3 * scale && bounds.w > other.y - 3 * scale;
    });
    if (!overlap) {
        occupied.push_back(bounds);
        auto* draw = ImGui::GetBackgroundDrawList();
        draw->AddRectFilled({left, top}, {left + width, top + height},
                            Alpha(IM_COL32(21, 21, 23, 245), opacity_), height * .5f);
        draw->AddText({left + 8 * scale, top + 5 * scale},
                      Alpha(IM_COL32(245, 245, 247, 255), opacity_), text.c_str());
    }
    ImGui::PopFont();
    ImGui::GetStyle().FontScaleDpi = previousScale;
    return !overlap;
}
void NameTags::Draw(JNIEnv* env, jobject player, ImVec2 anchor, ImVec2 frame) {
    if (!Visible() || !font_ || !bridge_ || !bridge_->Ready())
        return;
    if (!name_) {
        jclass type = env->GetObjectClass(player);
        name_ = env->GetMethodID(type, "getScoreboardName", "()Ljava/lang/String;");
        env->DeleteLocalRef(type);
    }
    auto value = static_cast<jstring>(env->CallObjectMethod(player, name_));
    std::string name = Utf8(JavaString(env, value));
    env->DeleteLocalRef(value);
    Tag& tag = tags_[name];
    ULONGLONG now = GetTickCount64();
    if (now - tag.sampled >= 100)
        Sample(env, player, tag);
    tag.seen = now;
    tag.opacity = Animate(tag.opacity, 1.f, 16.f);
    float opacity = opacity_ * tag.opacity;
    float scale = frame.y > 0 ? GetDpiForSystem() / 96.f : 1.f;
    float size = 16.f * scale;
    float previousScale = ImGui::GetStyle().FontScaleDpi;
    ImGui::GetStyle().FontScaleDpi = 1.f;
    ImGui::PushFont(font_, size);
    auto* draw = ImGui::GetBackgroundDrawList();
    std::string health = "[" + tag.health + "]";
    float prefixWidth =
        tag.prefix.empty() ? 0.f : ImGui::CalcTextSize(tag.prefix.c_str()).x + 5 * scale;
    float nameWidth = ImGui::CalcTextSize(tag.name.c_str()).x;
    float healthWidth = ImGui::CalcTextSize(health.c_str()).x;
    float width = 22 * scale + prefixWidth + nameWidth + 6 * scale + healthWidth;
    bool equipment = Read(state_->features.nameEquipment) != 0;
    bool enchantments = Read(state_->features.nameEnchantments) != 0;
    size_t rows = 0;
    if (equipment && enchantments)
        for (const Item& item : tag.items)
            rows = std::max(rows, item.enchantments.size());
    float equipmentHeight =
        equipment && !tag.items.empty() ? (32.f + float(rows) * 10.f) * scale : 0;
    float x =
        std::clamp(std::round(anchor.x - width * .5f), 2.f, std::max(2.f, frame.x - width - 2));
    float y = std::max(2.f + equipmentHeight, anchor.y - 39 * scale - (1.f - opacity) * 5 * scale);
    draw->AddRectFilled({x, y}, {x + width, y + 34 * scale},
                        Alpha(IM_COL32(21, 21, 23, 255), opacity * .96f), 17 * scale);
    float textY = std::round(y + (34 * scale - ImGui::GetFontSize()) * .5f);
    ImU32 white = Alpha(IM_COL32(245, 245, 247, 255), opacity);
    float prefixX = x + 11 * scale;
    for (const auto& [text, color] : tag.prefixRuns) {
        draw->AddText({prefixX, textY}, Alpha(color, opacity), text.c_str());
        prefixX += ImGui::CalcTextSize(text.c_str()).x;
    }
    draw->AddText({x + 11 * scale + prefixWidth, textY}, white, tag.name.c_str());
    ImVec2 healthPos{x + 17 * scale + prefixWidth + nameWidth, textY};
    draw->AddText(healthPos, white, "[");
    healthPos.x += ImGui::CalcTextSize("[").x;
    float ratio = std::clamp(std::strtof(tag.health.c_str(), nullptr) / 20.f, 0.f, 1.f) * 4.f;
    const ImVec4 colors[]{{1.f, .28f, .28f, 1},
                          {1.f, .57f, .22f, 1},
                          {.98f, .84f, .25f, 1},
                          {.65f, .86f, .30f, 1},
                          {.30f, .84f, .46f, 1}};
    unsigned first = std::min(unsigned(ratio), 3u);
    float amount = ratio - first;
    ImVec4 color{colors[first].x + (colors[first + 1].x - colors[first].x) * amount,
                 colors[first].y + (colors[first + 1].y - colors[first].y) * amount,
                 colors[first].z + (colors[first + 1].z - colors[first].z) * amount, opacity};
    draw->AddText(healthPos, ImGui::ColorConvertFloat4ToU32(color), tag.health.c_str());
    healthPos.x += ImGui::CalcTextSize(tag.health.c_str()).x;
    draw->AddText(healthPos, white, "]");
    ImGui::PopFont();
    if (equipment) {
        ImGui::PushFont(ImGui::GetIO().FontDefault, 10.f * scale);
        std::array<float, 6> widths{};
        unsigned itemIndex = 0;
        float total = 0;
        for (const Item& item : tag.items) {
            auto icon = icons_.find(item.id);
            float itemWidth =
                (icon == icons_.end() || item.count > 1 ? 22.f : icon->second.width) * scale;
            if (enchantments)
                for (const auto& text : item.enchantments)
                    itemWidth = std::max(itemWidth, ImGui::CalcTextSize(text.c_str()).x);
            widths[itemIndex] = itemWidth + 6 * scale;
            total += widths[itemIndex++] + 3 * scale;
        }
        total = std::max(0.f, total - 3 * scale);
        float equipmentX =
            std::clamp(anchor.x - total * .5f, 2.f, std::max(2.f, frame.x - total - 2));
        float itemY = y - 29 * scale;
        for (size_t index = 0; index < tag.items.size(); ++index) {
            const Item& item = tag.items[index];
            size_t count = enchantments ? item.enchantments.size() : 0;
            float center = equipmentX + widths[index] * .5f;
            auto icon = icons_.find(item.id);
            float iconWidth = icon == icons_.end() ? 22.f : icon->second.width;
            float iconHeight = icon == icons_.end() ? 22.f : icon->second.height;
            float itemX = center - iconWidth * scale * .5f;
            draw->AddRectFilled({equipmentX, itemY - count * 10 * scale - 3 * scale},
                                {equipmentX + widths[index], y - 4 * scale},
                                Alpha(IM_COL32(21, 21, 23, 255), opacity * .88f), 5 * scale);
            if (icon != icons_.end() && texture_)
                draw->AddImage(ImTextureID(texture_), {itemX, itemY + (22 - iconHeight) * scale},
                               {itemX + iconWidth * scale, itemY + 22 * scale},
                               icon->second.minimum, icon->second.maximum,
                               Alpha(IM_COL32_WHITE, opacity));
            for (size_t row = 0; row < count; ++row) {
                const std::string& text = item.enchantments[row];
                draw->AddText({std::round(center - ImGui::CalcTextSize(text.c_str()).x * .5f),
                               itemY - float(count - row) * 10 * scale},
                              Alpha(IM_COL32(231, 232, 235, 255), opacity), text.c_str());
            }
            if (item.count > 1) {
                std::string number = std::to_string(item.count);
                float numberX = itemX + 22 * scale - ImGui::CalcTextSize(number.c_str()).x;
                draw->AddText({numberX + 1, itemY + 13 * scale + 1},
                              Alpha(IM_COL32(0, 0, 0, 255), opacity), number.c_str());
                draw->AddText({numberX, itemY + 13 * scale}, Alpha(IM_COL32_WHITE, opacity),
                              number.c_str());
            }
            equipmentX += widths[index] + 3 * scale;
        }
        ImGui::PopFont();
    }
    ImGui::GetStyle().FontScaleDpi = previousScale;
    InterlockedIncrement(&state_->nameTagsDrawn);
}
void NameTags::Shutdown() {
    if (texture_)
        glDeleteTextures(1, &texture_);
    texture_ = 0;
    icons_.clear();
    tags_.clear();
    opacity_ = 0;
}
}
