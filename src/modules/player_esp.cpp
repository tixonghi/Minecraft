#include "player_esp.hpp"
#include "game_bridge.hpp"
#include "widgets.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace leon {
namespace {
struct ClipPoint {
    double x, y, w;
};
void DrawWireBox(const std::array<double, 6>& bounds, const std::array<float, 16>& matrix,
                 ImVec2 frame, float opacity, bool corners = false, bool outline = false,
                 ImU32 color = IM_COL32_WHITE) {
    std::array<ClipPoint, 8> points{};
    for (int index = 0; index < 8; ++index) {
        double x = bounds[index & 1 ? 3 : 0], y = bounds[index & 2 ? 4 : 1],
               z = bounds[index & 4 ? 5 : 2];
        points[index] = {matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12],
                         matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13],
                         matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15]};
    }
    auto project = [&](ClipPoint value) {
        return ImVec2{float((value.x / value.w * .5 + .5) * frame.x),
                      float((.5 - value.y / value.w * .5) * frame.y)};
    };
    auto* draw = ImGui::GetBackgroundDrawList();
    std::array<std::pair<ImVec2, ImVec2>, 24> lines{};
    unsigned count = 0;
    auto segment = [&](ClipPoint a, ClipPoint b) {
        if (a.w < .05 && b.w < .05)
            return;
        if (a.w < .05 || b.w < .05) {
            double amount = (.05 - a.w) / (b.w - a.w);
            ClipPoint intersection{a.x + (b.x - a.x) * amount, a.y + (b.y - a.y) * amount, .05};
            if (a.w < .05)
                a = intersection;
            else
                b = intersection;
        }
        lines[count++] = {project(a), project(b)};
    };
    auto interpolate = [](ClipPoint a, ClipPoint b, double amount) {
        return ClipPoint{a.x + (b.x - a.x) * amount, a.y + (b.y - a.y) * amount,
                         a.w + (b.w - a.w) * amount};
    };
    draw->PushClipRect({0, 0}, frame, true);
    for (int index = 0; index < 8; ++index)
        for (int axis = 1; axis <= 4; axis <<= 1) {
            if (index & axis)
                continue;
            ClipPoint a = points[index], b = points[index | axis];
            if (corners) {
                segment(a, interpolate(a, b, .25));
                segment(interpolate(a, b, .75), b);
            } else
                segment(a, b);
        }
    ImDrawListFlags flags = draw->Flags;
    draw->Flags &= ~ImDrawListFlags_AntiAliasedLines;
    if (outline)
        for (unsigned index = 0; index < count; ++index)
            draw->AddLine(lines[index].first, lines[index].second,
                          IM_COL32(0, 0, 0, int(230 * opacity)), 2.f);
    for (unsigned index = 0; index < count; ++index)
        draw->AddLine(lines[index].first, lines[index].second,
                      (color & 0xFFFFFF) | (unsigned((outline ? 255 : 235) * opacity) << 24), 1.f);
    draw->Flags = flags;
    draw->PopClipRect();
}
void DrawFlatBox(ImDrawList* draw, ImVec2 minimum, ImVec2 maximum, float opacity, bool corners) {
    ImDrawListFlags flags = draw->Flags;
    draw->Flags &= ~ImDrawListFlags_AntiAliasedLines;
    if (!corners) {
        draw->AddRect(minimum, maximum, IM_COL32(0, 0, 0, int(230 * opacity)), 0.f, 0, 2.f);
        draw->AddRect(minimum, maximum, IM_COL32(255, 255, 255, int(255 * opacity)), 0.f, 0, 1.f);
    } else {
        std::array<std::pair<ImVec2, ImVec2>, 8> lines{};
        unsigned count = 0;
        for (unsigned corner = 0; corner < 4; ++corner) {
            bool right = (corner & 1) != 0, bottom = (corner & 2) != 0;
            ImVec2 point{right ? maximum.x : minimum.x, bottom ? maximum.y : minimum.y};
            lines[count++] = {
                point, {point.x + (right ? -1 : 1) * (maximum.x - minimum.x) * .25f, point.y}};
            lines[count++] = {
                point, {point.x, point.y + (bottom ? -1 : 1) * (maximum.y - minimum.y) * .25f}};
        }
        for (const auto& line : lines)
            draw->AddLine(line.first, line.second, IM_COL32(0, 0, 0, int(230 * opacity)), 2.f);
        for (const auto& line : lines)
            draw->AddLine(line.first, line.second, IM_COL32(255, 255, 255, int(255 * opacity)),
                          1.f);
    }
    draw->Flags = flags;
}

bool ProjectBox(const std::array<double, 6>& bounds, const std::array<float, 16>& matrix,
                ImVec2 frame, ImVec2& minimum, ImVec2& maximum) {
    constexpr double nearPlane = .05;
    std::array<ClipPoint, 8> points{};
    minimum = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    maximum = {-minimum.x, -minimum.y};
    auto include = [&](ClipPoint point) {
        if (point.w < nearPlane)
            return;
        float x = float((point.x / point.w * .5 + .5) * frame.x);
        float y = float((.5 - point.y / point.w * .5) * frame.y);
        minimum.x = std::min(minimum.x, x);
        minimum.y = std::min(minimum.y, y);
        maximum.x = std::max(maximum.x, x);
        maximum.y = std::max(maximum.y, y);
    };
    for (int index = 0; index < 8; ++index) {
        double x = bounds[index & 1 ? 3 : 0];
        double y = bounds[index & 2 ? 4 : 1];
        double z = bounds[index & 4 ? 5 : 2];
        points[index] = {matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12],
                         matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13],
                         matrix[3] * x + matrix[7] * y + matrix[11] * z + matrix[15]};
        include(points[index]);
    }
    for (int index = 0; index < 8; ++index) {
        for (int axis = 1; axis <= 4; axis <<= 1) {
            if (index & axis)
                continue;
            auto a = points[index];
            auto b = points[index | axis];
            if ((a.w < nearPlane) == (b.w < nearPlane))
                continue;
            double amount = (nearPlane - a.w) / (b.w - a.w);
            include({a.x + (b.x - a.x) * amount, a.y + (b.y - a.y) * amount, nearPlane});
        }
    }
    if (!std::isfinite(minimum.x) || !std::isfinite(minimum.y) || maximum.x < 0 || maximum.y < 0 ||
        minimum.x > frame.x || minimum.y > frame.y || maximum.x <= minimum.x ||
        maximum.y <= minimum.y)
        return false;
    minimum = {std::round(std::clamp(minimum.x, 0.f, frame.x - 1)),
               std::round(std::clamp(minimum.y, 0.f, frame.y - 1))};
    maximum = {std::round(std::clamp(maximum.x, 0.f, frame.x - 1)),
               std::round(std::clamp(maximum.y, 0.f, frame.y - 1))};
    return maximum.x > minimum.x && maximum.y > minimum.y;
}
}

jclass PlayerEsp::Load(JNIEnv* env, jobject loader, jmethodID load, const char* name) {
    jstring text = env->NewStringUTF(name);
    jobject found = env->CallObjectMethod(loader, load, text);
    env->DeleteLocalRef(text);
    if (!found || env->ExceptionCheck())
        return nullptr;
    auto result = static_cast<jclass>(env->NewGlobalRef(found));
    env->DeleteLocalRef(found);
    classes_.push_back(result);
    return result;
}

bool PlayerEsp::Prepare(JNIEnv* env, jclass minecraft) {
    if (!env || !minecraft || env->PushLocalFrame(32) != JNI_OK)
        return false;
    env->GetJavaVM(&vm_);
    minecraft_ = static_cast<jclass>(env->NewGlobalRef(minecraft));
    classes_.push_back(minecraft_);
    jclass classType = env->FindClass("java/lang/Class");
    jclass loaderType = env->FindClass("java/lang/ClassLoader");
    jmethodID classLoader =
        env->GetMethodID(classType, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jmethodID load =
        env->GetMethodID(loaderType, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jobject loader = env->CallObjectMethod(minecraft, classLoader);
    auto renderer = Load(env, loader, load, "net.minecraft.client.renderer.GameRenderer");
    auto gameState = Load(env, loader, load, "net.minecraft.client.renderer.state.GameRenderState");
    auto levelState =
        Load(env, loader, load, "net.minecraft.client.renderer.state.level.LevelRenderState");
    auto camera =
        Load(env, loader, load, "net.minecraft.client.renderer.state.level.CameraRenderState");
    auto level = Load(env, loader, load, "net.minecraft.client.multiplayer.ClientLevel");
    auto entity = Load(env, loader, load, "net.minecraft.world.entity.Entity");
    auto vector = Load(env, loader, load, "net.minecraft.world.phys.Vec3");
    auto box = Load(env, loader, load, "net.minecraft.world.phys.AABB");
    auto delta = Load(env, loader, load, "net.minecraft.client.DeltaTracker");
    auto matrix = Load(env, loader, load, "org.joml.Matrix4f");
    jclass list = env->FindClass("java/util/List");
    bool loaded = renderer && gameState && levelState && camera && level && entity && vector &&
                  box && delta && matrix && !env->ExceptionCheck();
    if (loaded) {
        instance_ =
            env->GetStaticMethodID(minecraft, "getInstance", "()Lnet/minecraft/client/Minecraft;");
        level_ =
            env->GetFieldID(minecraft, "level", "Lnet/minecraft/client/multiplayer/ClientLevel;");
        localPlayer_ =
            env->GetFieldID(minecraft, "player", "Lnet/minecraft/client/player/LocalPlayer;");
        renderer_ = env->GetFieldID(minecraft, "gameRenderer",
                                    "Lnet/minecraft/client/renderer/GameRenderer;");
        renderState_ = env->GetMethodID(renderer, "gameRenderState",
                                        "()Lnet/minecraft/client/renderer/state/GameRenderState;");
        levelState_ =
            env->GetFieldID(gameState, "levelRenderState",
                            "Lnet/minecraft/client/renderer/state/level/LevelRenderState;");
        camera_ = env->GetFieldID(levelState, "cameraRenderState",
                                  "Lnet/minecraft/client/renderer/state/level/CameraRenderState;");
        cameraPosition_ = env->GetFieldID(camera, "pos", "Lnet/minecraft/world/phys/Vec3;");
        cameraReady_ = env->GetFieldID(camera, "initialized", "Z");
        projection_ = env->GetFieldID(camera, "projectionMatrix", "Lorg/joml/Matrix4f;");
        view_ = env->GetFieldID(camera, "viewRotationMatrix", "Lorg/joml/Matrix4f;");
        deltaTracker_ =
            env->GetMethodID(minecraft, "getDeltaTracker", "()Lnet/minecraft/client/DeltaTracker;");
        partialTick_ = env->GetMethodID(delta, "getGameTimeDeltaPartialTick", "(Z)F");
        players_ = env->GetMethodID(level, "players", "()Ljava/util/List;");
        size_ = env->GetMethodID(list, "size", "()I");
        get_ = env->GetMethodID(list, "get", "(I)Ljava/lang/Object;");
        bounds_ = env->GetMethodID(entity, "getBoundingBox", "()Lnet/minecraft/world/phys/AABB;");
        alive_ = env->GetMethodID(entity, "isAlive", "()Z");
        matrixGet_ = env->GetMethodID(matrix, "get", "([F)[F");
        const char* axes[]{"x", "y", "z"};
        const char* old[]{"xOld", "yOld", "zOld"};
        const char* current[]{"getX", "getY", "getZ"};
        const char* bounds[]{"minX", "minY", "minZ", "maxX", "maxY", "maxZ"};
        for (int index = 0; index < 3; ++index) {
            vector_[index] = env->GetFieldID(vector, axes[index], "D");
            previous_[index] = env->GetFieldID(entity, old[index], "D");
            position_[index] = env->GetMethodID(entity, current[index], "()D");
        }
        for (int index = 0; index < 6; ++index)
            box_[index] = env->GetFieldID(box, bounds[index], "D");
        matrixBuffer_ = static_cast<jfloatArray>(env->NewGlobalRef(env->NewFloatArray(16)));
    }
    ready_ = loaded && !env->ExceptionCheck() && matrixBuffer_;
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->PopLocalFrame(nullptr);
    return ready_;
}

bool PlayerEsp::ReadFrame(JNIEnv* env, SharedState& state, ImVec2 frame) {
    jobject client = env->CallStaticObjectMethod(minecraft_, instance_);
    jobject level = env->GetObjectField(client, level_);
    jobject local = env->GetObjectField(client, localPlayer_);
    if (!level || !local)
        return false;
    jobject renderer = env->GetObjectField(client, renderer_);
    jobject gameState = env->CallObjectMethod(renderer, renderState_);
    jobject levelState = env->GetObjectField(gameState, levelState_);
    jobject camera = env->GetObjectField(levelState, camera_);
    if (!camera || !env->GetBooleanField(camera, cameraReady_))
        return false;
    jobject cameraPosition = env->GetObjectField(camera, cameraPosition_);
    jobject projection = env->GetObjectField(camera, projection_);
    jobject view = env->GetObjectField(camera, view_);
    if (!cameraPosition || !projection || !view)
        return false;
    std::array<float, 16> p{}, v{}, combined{};
    env->DeleteLocalRef(env->CallObjectMethod(projection, matrixGet_, matrixBuffer_));
    env->GetFloatArrayRegion(matrixBuffer_, 0, 16, p.data());
    env->DeleteLocalRef(env->CallObjectMethod(view, matrixGet_, matrixBuffer_));
    env->GetFloatArrayRegion(matrixBuffer_, 0, 16, v.data());
    for (int column = 0; column < 4; ++column)
        for (int row = 0; row < 4; ++row)
            for (int index = 0; index < 4; ++index)
                combined[column * 4 + row] += p[index * 4 + row] * v[column * 4 + index];
    std::array<double, 3> cameraCoordinates{};
    for (int axis = 0; axis < 3; ++axis)
        cameraCoordinates[axis] = env->GetDoubleField(cameraPosition, vector_[axis]);
    jobject tracker = env->CallObjectMethod(client, deltaTracker_);
    float partial = env->CallFloatMethod(tracker, partialTick_, JNI_TRUE);
    jobject players = env->CallObjectMethod(level, players_);
    int count = env->CallIntMethod(players, size_);
    auto* draw = ImGui::GetBackgroundDrawList();
    int candidates = 0, boxes = 0;
    for (int index = 0; index < count && !env->ExceptionCheck(); ++index) {
        jobject player = env->CallObjectMethod(players, get_, index);
        if (!player)
            continue;
        if (!env->IsSameObject(player, local)) {
            ++candidates;
            jobject box = env->CallObjectMethod(player, bounds_);
            std::array<double, 6> coordinates{};
            for (int axis = 0; axis < 3; ++axis) {
                double current = env->CallDoubleMethod(player, position_[axis]);
                double previous = env->GetDoubleField(player, previous_[axis]);
                double offset = (previous - current) * (1.0 - partial) - cameraCoordinates[axis];
                coordinates[axis] = env->GetDoubleField(box, box_[axis]) + offset;
                coordinates[axis + 3] = env->GetDoubleField(box, box_[axis + 3]) + offset;
            }
            ImVec2 minimum, maximum;
            if (ProjectBox(coordinates, combined, frame, minimum, maximum)) {
                if (hitBoxOpacity_ > .001f)
                    DrawWireBox(coordinates, combined, frame, hitBoxOpacity_);
                if (opacity_ > .001f) {
                    bool corners = Read(state.features.espStyle) == 1;
                    if (Read(state.features.espProjection) == 1)
                        DrawWireBox(coordinates, combined, frame, opacity_, corners, true);
                    else
                        DrawFlatBox(draw, minimum, maximum, opacity_, corners);
                    ++boxes;
                }
                nameTags_.Draw(env, player, {(minimum.x + maximum.x) * .5f, minimum.y}, frame);
            }
            env->DeleteLocalRef(box);
        }
        env->DeleteLocalRef(player);
    }
    bool itemBoxes = opacity_ > .001f && Read(state.features.espItems);
    bool itemLabels = nameTags_.Visible() && Read(state.features.nameItems);
    if (bridge_ && bridge_->Ready() && (itemBoxes || itemLabels)) {
        ULONGLONG now = GetTickCount64();
        if (!env->IsSameObject(level, itemWorld_) || now - itemSample_ >= 100) {
            ClearItems(env);
            itemWorld_ = env->NewWeakGlobalRef(level);
            itemSample_ = now;
            auto items = bridge_->DroppedItems(env);
            int total = items ? std::min(192, int(env->GetArrayLength(items))) : 0;
            for (int index = 0; index < total && !env->ExceptionCheck(); ++index) {
                jobject item = env->GetObjectArrayElement(items, index);
                if (!item)
                    continue;
                std::string name;
                if (itemLabels) {
                    jstring value = bridge_->DroppedName(env, item);
                    if (value) {
                        const jchar* chars = env->GetStringChars(value, nullptr);
                        if (chars) {
                            int length = std::min(128, int(env->GetStringLength(value)));
                            if (length && chars[length - 1] >= 0xD800 &&
                                chars[length - 1] <= 0xDBFF)
                                --length;
                            int bytes = WideCharToMultiByte(CP_UTF8, 0,
                                                            reinterpret_cast<const wchar_t*>(chars),
                                                            length, nullptr, 0, nullptr, nullptr);
                            name.resize(bytes);
                            WideCharToMultiByte(CP_UTF8, 0, reinterpret_cast<const wchar_t*>(chars),
                                                length, name.data(), bytes, nullptr, nullptr);
                            env->ReleaseStringChars(value, chars);
                        }
                        env->DeleteLocalRef(value);
                    }
                }
                auto reference = env->NewWeakGlobalRef(item);
                if (reference)
                    dropped_.push_back({reference, std::move(name)});
                env->DeleteLocalRef(item);
            }
            env->DeleteLocalRef(items);
        }
        std::vector<ImVec4> occupied;
        occupied.reserve(64);
        unsigned rendered = 0;
        for (const auto& item : dropped_) {
            if (env->ExceptionCheck() || rendered >= 128)
                break;
            jobject entity = env->NewLocalRef(item.entity);
            if (!entity)
                continue;
            if (env->CallBooleanMethod(entity, alive_)) {
                std::array<double, 6> coordinates{};
                for (unsigned axis = 0; axis < 3; ++axis) {
                    double current = env->CallDoubleMethod(entity, position_[axis]);
                    double previous = env->GetDoubleField(entity, previous_[axis]);
                    double center =
                        previous + (current - previous) * partial - cameraCoordinates[axis];
                    coordinates[axis] = center - (axis == 1 ? 0 : .125);
                    coordinates[axis + 3] = center + (axis == 1 ? .25 : .125);
                }
                ImVec2 minimum, maximum;
                if (ProjectBox(coordinates, combined, frame, minimum, maximum)) {
                    if (itemBoxes) {
                        bool corners = Read(state.features.espStyle) != 0;
                        if (Read(state.features.espProjection))
                            DrawWireBox(coordinates, combined, frame, opacity_, corners, true);
                        else
                            DrawFlatBox(draw, minimum, maximum, opacity_, corners);
                    }
                    if (itemLabels && occupied.size() < 64)
                        nameTags_.DrawItem(item.name, {(minimum.x + maximum.x) * .5f, minimum.y},
                                           frame, occupied);
                    ++rendered;
                }
            }
            env->DeleteLocalRef(entity);
        }
    }
    if (bridge_)
        for (const auto& box : bridge_->NetworkBoxes()) {
            std::array<double, 6> coordinates{};
            for (unsigned axis = 0; axis < 3; ++axis) {
                coordinates[axis] = box.minimum[axis] - cameraCoordinates[axis];
                coordinates[axis + 3] = box.maximum[axis] - cameraCoordinates[axis];
            }
            DrawWireBox(coordinates, combined, frame, 1.f, false, true, box.color);
        }
    Write(state.espPlayers, candidates);
    Write(state.espBoxes, boxes);
    return !env->ExceptionCheck();
}

void PlayerEsp::Draw(SharedState& state, ImVec2 frame) {
    Write(state.espPlayers, 0);
    Write(state.espBoxes, 0);
    opacity_ = Animate(opacity_, Read(state.espEnabled) ? 1.f : 0.f, 20.f);
    hitBoxOpacity_ = Animate(
        hitBoxOpacity_,
        Read(state.features.hitBox) && Read(state.features.hitBoxVisible) ? 1.f : 0.f, 20.f);
    nameTags_.Begin(state);
    bool network = Read(state.features.backtrack) && Read(state.features.backtrackRender) ||
                   Read(state.features.fakeLag) && Read(state.features.fakeLagRender);
    if ((opacity_ <= .001f && hitBoxOpacity_ <= .001f && !nameTags_.Visible() && !network) ||
        !ready_)
        return;
    JNIEnv* env = nullptr;
    if (vm_->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_8) != JNI_OK)
        return;
    if (env->PushLocalFrame(32) != JNI_OK) {
        env->ExceptionClear();
        return;
    }
    LARGE_INTEGER start{}, end{}, frequency{};
    QueryPerformanceCounter(&start);
    ReadFrame(env, state, frame);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        Write(state.espReady, -1);
    }
    env->PopLocalFrame(nullptr);
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    double micros = double(end.QuadPart - start.QuadPart) * 1000000.0 / frequency.QuadPart;
    averageMicros_ = averageMicros_ == 0 ? micros : averageMicros_ * .9 + micros * .1;
    Write(state.espMicros, LONG(std::round(averageMicros_)));
    InterlockedIncrement(&state.espFrames);
}

void PlayerEsp::InitializeGraphics(HMODULE module, GameBridge* bridge, ImFont* font) {
    bridge_ = bridge;
    nameTags_.Initialize(module, bridge, font);
}
void PlayerEsp::ShutdownGraphics() {
    nameTags_.Shutdown();
}

void PlayerEsp::ClearItems(JNIEnv* env) {
    for (const auto& item : dropped_)
        env->DeleteWeakGlobalRef(item.entity);
    dropped_.clear();
    if (itemWorld_)
        env->DeleteWeakGlobalRef(itemWorld_);
    itemWorld_ = nullptr;
}
void PlayerEsp::Release(JNIEnv* env) {
    if (env) {
        ClearItems(env);
        for (jclass type : classes_)
            env->DeleteGlobalRef(type);
        if (matrixBuffer_)
            env->DeleteGlobalRef(matrixBuffer_);
    }
    classes_.clear();
    minecraft_ = nullptr;
    matrixBuffer_ = nullptr;
    ready_ = false;
}
}
