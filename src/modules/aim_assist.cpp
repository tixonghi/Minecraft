#include "aim_assist.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <string_view>

namespace leon {
namespace {
double Distance(AimVector a, AimVector b) {
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                     (a.z - b.z) * (a.z - b.z));
}
AimVector Closest(AimVector point, AimBounds box) {
    return {std::clamp(point.x, box.minimum.x, box.maximum.x),
            std::clamp(point.y, box.minimum.y, box.maximum.y),
            std::clamp(point.z, box.minimum.z, box.maximum.z)};
}
}
jclass AimAssist::Load(JNIEnv* env, jobject loader, jmethodID load, const char* name) {
    if (env->ExceptionCheck())
        return nullptr;
    jstring text = env->NewStringUTF(name);
    jobject found = env->CallObjectMethod(loader, load, text);
    env->DeleteLocalRef(text);
    if (!found || env->ExceptionCheck())
        return nullptr;
    jclass result = static_cast<jclass>(env->NewGlobalRef(found));
    env->DeleteLocalRef(found);
    classes_.push_back(result);
    return result;
}
bool AimAssist::Prepare(JNIEnv* env, jclass minecraft) {
    if (env->PushLocalFrame(64) != JNI_OK)
        return false;
    jclass classType = env->FindClass("java/lang/Class");
    jclass loaderType = env->FindClass("java/lang/ClassLoader");
    jmethodID getLoader =
        env->GetMethodID(classType, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jmethodID load =
        env->GetMethodID(loaderType, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jobject loader = env->CallObjectMethod(minecraft, getLoader);
    auto entity = Load(env, loader, load, "net.minecraft.world.entity.Entity");
    auto world = Load(env, loader, load, "net.minecraft.world.level.Level");
    auto component = Load(env, loader, load, "net.minecraft.network.chat.Component");
    auto renderer = Load(env, loader, load, "net.minecraft.client.renderer.GameRenderer");
    auto gameState = Load(env, loader, load, "net.minecraft.client.renderer.state.GameRenderState");
    auto levelState =
        Load(env, loader, load, "net.minecraft.client.renderer.state.level.LevelRenderState");
    auto camera =
        Load(env, loader, load, "net.minecraft.client.renderer.state.level.CameraRenderState");
    auto matrix = Load(env, loader, load, "org.joml.Matrix4f");
    auto hit = Load(env, loader, load, "net.minecraft.world.phys.HitResult");
    auto hitType = Load(env, loader, load, "net.minecraft.world.phys.HitResult$Type");
    auto block = Load(env, loader, load, "net.minecraft.world.level.ClipContext$Block");
    auto fluid = Load(env, loader, load, "net.minecraft.world.level.ClipContext$Fluid");
    playerClass_ = Load(env, loader, load, "net.minecraft.world.entity.player.Player");
    animalClass_ = Load(env, loader, load, "net.minecraft.world.entity.animal.Animal");
    mobClass_ = Load(env, loader, load, "net.minecraft.world.entity.Mob");
    boxClass_ = Load(env, loader, load, "net.minecraft.world.phys.AABB");
    vectorClass_ = Load(env, loader, load, "net.minecraft.world.phys.Vec3");
    clipClass_ = Load(env, loader, load, "net.minecraft.world.level.ClipContext");
    if (!env->ExceptionCheck() && clipClass_) {
        auto list = env->FindClass("java/util/List");
        level_ =
            env->GetFieldID(minecraft, "level", "Lnet/minecraft/client/multiplayer/ClientLevel;");
        renderer_ = env->GetFieldID(minecraft, "gameRenderer",
                                    "Lnet/minecraft/client/renderer/GameRenderer;");
        renderState_ = env->GetMethodID(renderer, "gameRenderState",
                                        "()Lnet/minecraft/client/renderer/state/GameRenderState;");
        levelState_ =
            env->GetFieldID(gameState, "levelRenderState",
                            "Lnet/minecraft/client/renderer/state/level/LevelRenderState;");
        camera_ = env->GetFieldID(levelState, "cameraRenderState",
                                  "Lnet/minecraft/client/renderer/state/level/CameraRenderState;");
        projection_ = env->GetFieldID(camera, "projectionMatrix", "Lorg/joml/Matrix4f;");
        matrixGet_ = env->GetMethodID(matrix, "get", "([F)[F");
        matrixBuffer_ = static_cast<jfloatArray>(env->NewGlobalRef(env->NewFloatArray(16)));
        bounds_ = env->GetMethodID(entity, "getBoundingBox", "()Lnet/minecraft/world/phys/AABB;");
        boxConstructor_ = env->GetMethodID(boxClass_, "<init>", "(DDDDDD)V");
        vectorConstructor_ = env->GetMethodID(vectorClass_, "<init>", "(DDD)V");
        clipConstructor_ =
            env->GetMethodID(clipClass_, "<init>",
                             "(Lnet/minecraft/world/phys/Vec3;Lnet/minecraft/world/phys/Vec3;Lnet/"
                             "minecraft/world/level/ClipContext$Block;Lnet/minecraft/world/level/"
                             "ClipContext$Fluid;Lnet/minecraft/world/entity/Entity;)V");
        entities_ = env->GetMethodID(
            world, "getEntities",
            "(Lnet/minecraft/world/entity/Entity;Lnet/minecraft/world/phys/AABB;)Ljava/util/List;");
        clip_ = env->GetMethodID(
            world, "clip",
            "(Lnet/minecraft/world/level/ClipContext;)Lnet/minecraft/world/phys/BlockHitResult;");
        hitType_ = env->GetMethodID(hit, "getType", "()Lnet/minecraft/world/phys/HitResult$Type;");
        listSize_ = env->GetMethodID(list, "size", "()I");
        listGet_ = env->GetMethodID(list, "get", "(I)Ljava/lang/Object;");
        entityId_ = env->GetMethodID(entity, "getId", "()I");
        alive_ = env->GetMethodID(entity, "isAlive", "()Z");
        spectator_ = env->GetMethodID(entity, "isSpectator", "()Z");
        invisible_ = env->GetMethodID(entity, "isInvisible", "()Z");
        name_ = env->GetMethodID(entity, "getName", "()Lnet/minecraft/network/chat/Component;");
        string_ = env->GetMethodID(component, "getString", "()Ljava/lang/String;");
        eye_ = env->GetMethodID(entity, "getEyePosition", "()Lnet/minecraft/world/phys/Vec3;");
        yaw_ = env->GetMethodID(entity, "getYRot", "()F");
        pitch_ = env->GetMethodID(entity, "getXRot", "()F");
        turn_ = env->GetMethodID(entity, "turn", "(DD)V");
        const char* axes[]{"x", "y", "z"};
        const char* bounds[]{"minX", "minY", "minZ", "maxX", "maxY", "maxZ"};
        for (unsigned index = 0; index < 3; ++index)
            vector_[index] = env->GetFieldID(vectorClass_, axes[index], "D");
        for (unsigned index = 0; index < 6; ++index)
            box_[index] = env->GetFieldID(boxClass_, bounds[index], "D");
        auto enumValue = [&](jclass type, const char* name, const char* signature) {
            jfieldID field = env->GetStaticFieldID(type, name, signature);
            return env->NewGlobalRef(env->GetStaticObjectField(type, field));
        };
        collider_ = enumValue(block, "COLLIDER", "Lnet/minecraft/world/level/ClipContext$Block;");
        fluidNone_ = enumValue(fluid, "NONE", "Lnet/minecraft/world/level/ClipContext$Fluid;");
        miss_ = enumValue(hitType, "MISS", "Lnet/minecraft/world/phys/HitResult$Type;");
    }
    ready_ = !env->ExceptionCheck() && turn_ && entities_ && matrixBuffer_ && miss_;
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->PopLocalFrame(nullptr);
    return ready_;
}
AimVector AimAssist::Vector(JNIEnv* env, jobject value) const {
    return {env->GetDoubleField(value, vector_[0]), env->GetDoubleField(value, vector_[1]),
            env->GetDoubleField(value, vector_[2])};
}
AimBounds AimAssist::Bounds(JNIEnv* env, jobject entity) const {
    jobject box = env->CallObjectMethod(entity, bounds_);
    if (!box)
        return {};
    AimBounds result{{env->GetDoubleField(box, box_[0]), env->GetDoubleField(box, box_[1]),
                      env->GetDoubleField(box, box_[2])},
                     {env->GetDoubleField(box, box_[3]), env->GetDoubleField(box, box_[4]),
                      env->GetDoubleField(box, box_[5])}};
    env->DeleteLocalRef(box);
    return result;
}
AimVector AimAssist::Point(AimBounds box, unsigned index) const {
    constexpr double fractions[][3]{{.5, .76, .5},  {.5, .9, .5},   {.5, .55, .5},  {.22, .72, .5},
                                    {.78, .72, .5}, {.5, .72, .22}, {.5, .72, .78}, {.5, .35, .5}};
    return {box.minimum.x + (box.maximum.x - box.minimum.x) * fractions[index][0],
            box.minimum.y + (box.maximum.y - box.minimum.y) * fractions[index][1],
            box.minimum.z + (box.maximum.z - box.minimum.z) * fractions[index][2]};
}
bool AimAssist::Visible(JNIEnv* env, jobject world, jobject player, AimVector eye,
                        AimVector point) const {
    jobject from = env->NewObject(vectorClass_, vectorConstructor_, eye.x, eye.y, eye.z);
    jobject to = env->NewObject(vectorClass_, vectorConstructor_, point.x, point.y, point.z);
    jobject context =
        env->NewObject(clipClass_, clipConstructor_, from, to, collider_, fluidNone_, player);
    jobject hit = env->CallObjectMethod(world, clip_, context);
    jobject type = hit ? env->CallObjectMethod(hit, hitType_) : nullptr;
    bool clear = type && env->IsSameObject(type, miss_);
    env->DeleteLocalRef(type);
    env->DeleteLocalRef(hit);
    env->DeleteLocalRef(context);
    env->DeleteLocalRef(from);
    env->DeleteLocalRef(to);
    return clear;
}
bool AimAssist::Friend(JNIEnv* env, jobject entity, const SharedState& state) const {
    jobject component = env->CallObjectMethod(entity, name_);
    auto name =
        component ? static_cast<jstring>(env->CallObjectMethod(component, string_)) : nullptr;
    if (!name)
        return false;
    const char* value = env->GetStringUTFChars(name, nullptr);
    bool found = false;
    if (value) {
        std::string_view friends(state.friends, strnlen_s(state.friends, sizeof(state.friends)));
        while (!friends.empty()) {
            size_t end = friends.find('\n');
            auto entry = friends.substr(0, end);
            if (entry.size() == strlen(value) &&
                _strnicmp(entry.data(), value, entry.size()) == 0) {
                found = true;
                break;
            }
            if (end == std::string_view::npos)
                break;
            friends.remove_prefix(end + 1);
        }
        env->ReleaseStringUTFChars(name, value);
    }
    env->DeleteLocalRef(name);
    env->DeleteLocalRef(component);
    return found;
}
void AimAssist::Scan(JNIEnv* env, jobject world, jobject player, AimVector eye, AimAngles rotation,
                     SharedState& state) {
    double range = Read(state.features.aimDistance) * .1;
    double fov = Read(state.features.aimFov) * .5;
    jobject query = env->NewObject(boxClass_, boxConstructor_, eye.x - range, eye.y - range,
                                   eye.z - range, eye.x + range, eye.y + range, eye.z + range);
    jobject entities = env->CallObjectMethod(world, entities_, player, query);
    int count = entities ? env->CallIntMethod(entities, listSize_) : 0;
    int previousTarget = targetId_;
    unsigned previousPoint = point_;
    double bestScore = std::numeric_limits<double>::max();
    jobject best = nullptr;
    int bestId = -1, candidates = 0;
    unsigned bestPoint = 0;
    unsigned mask = Read(state.features.aimTargets);
    bool centerPoint = Read(state.features.aimPoint) == 2;
    for (int index = 0; index < count && !env->ExceptionCheck(); ++index) {
        if (env->PushLocalFrame(16) != JNI_OK)
            break;
        jobject entity = env->CallObjectMethod(entities, listGet_, index);
        bool isPlayer = env->IsInstanceOf(entity, playerClass_);
        bool isAnimal = !isPlayer && env->IsInstanceOf(entity, animalClass_);
        bool selected = isPlayer   ? (mask & 1)
                        : isAnimal ? (mask & 2)
                                   : (mask & 4) && env->IsInstanceOf(entity, mobClass_);
        bool valid = selected && !env->IsSameObject(entity, player) &&
                     env->CallBooleanMethod(entity, alive_) &&
                     !env->CallBooleanMethod(entity, spectator_);
        if (valid && (Read(state.features.aimIgnore) & 1))
            valid = !env->CallBooleanMethod(entity, invisible_);
        if (valid && isPlayer && (Read(state.features.aimIgnore) & 2))
            valid = !Friend(env, entity, state);
        if (valid) {
            AimBounds box = Bounds(env, entity);
            valid = Distance(eye, Closest(eye, box)) <= range;
            if (valid) {
                ++candidates;
                int id = env->CallIntMethod(entity, entityId_);
                for (unsigned point = 0; point < (centerPoint ? 1u : 8u); ++point) {
                    AimVector position = centerPoint ? AimCenterPoint(box) : Point(box, point);
                    double angle = AimConeAngle(rotation, eye, position);
                    if (angle > fov)
                        continue;
                    double score = angle + Distance(eye, position) * .12;
                    if (id == previousTarget)
                        score *= point == previousPoint ? .78 : .9;
                    if (score >= bestScore || (!Read(state.features.aimWalls) &&
                                               !Visible(env, world, player, eye, position)))
                        continue;
                    if (best)
                        env->DeleteWeakGlobalRef(best);
                    best = env->NewWeakGlobalRef(entity);
                    bestScore = score;
                    bestId = id;
                    bestPoint = point;
                }
            }
        }
        env->PopLocalFrame(nullptr);
    }
    if (target_)
        env->DeleteWeakGlobalRef(target_);
    target_ = best;
    point_ = bestPoint;
    targetId_ = bestId;
    if (previousTarget != bestId) {
        motion_.Stop();
        center_.Reset();
    }
    Write(state.aimCandidates, candidates);
    Write(state.aimTarget, targetId_);
    env->DeleteLocalRef(entities);
    env->DeleteLocalRef(query);
}
void AimAssist::ResetTarget(JNIEnv* env, SharedState& state) {
    if (target_)
        env->DeleteWeakGlobalRef(target_);
    target_ = nullptr;
    targetId_ = -1;
    scanAt_ = {};
    motion_.Stop();
    center_.Reset();
    Write(state.aimTarget, -1);
    Write(state.aimCandidates, 0);
    Write(state.aimInside, 0);
}
void AimAssist::Projection(JNIEnv* env, jobject client) {
    jobject renderer = env->GetObjectField(client, renderer_);
    jobject game = renderer ? env->CallObjectMethod(renderer, renderState_) : nullptr;
    jobject level = game ? env->GetObjectField(game, levelState_) : nullptr;
    jobject camera = level ? env->GetObjectField(level, camera_) : nullptr;
    jobject projection = camera ? env->GetObjectField(camera, projection_) : nullptr;
    if (projection) {
        env->DeleteLocalRef(env->CallObjectMethod(projection, matrixGet_, matrixBuffer_));
        jfloat y = 0;
        env->GetFloatArrayRegion(matrixBuffer_, 5, 1, &y);
        if (std::isfinite(y) && std::abs(y) > .01)
            projectionY_ = std::abs(y);
    }
    env->DeleteLocalRef(renderer);
    env->DeleteLocalRef(game);
    env->DeleteLocalRef(level);
    env->DeleteLocalRef(camera);
    env->DeleteLocalRef(projection);
}
void AimAssist::Frame(JNIEnv* env, jobject client, jobject player, SharedState& state) {
    if (!ready_)
        return;
    auto now = std::chrono::steady_clock::now();
    double seconds = std::chrono::duration<double>(now - previous_).count();
    previous_ = now;
    jobject world = env->GetObjectField(client, level_);
    inWorld_ = world && player;
    bool changed = !env->IsSameObject(world, world_) || !env->IsSameObject(player, player_);
    if (changed) {
        if (world_)
            env->DeleteWeakGlobalRef(world_);
        if (player_)
            env->DeleteWeakGlobalRef(player_);
        world_ = world ? env->NewWeakGlobalRef(world) : nullptr;
        player_ = player ? env->NewWeakGlobalRef(player) : nullptr;
        baseline_ = false;
        ResetTarget(env, state);
    }
    DWORD foreground = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    bool active = !Read(state.freeCamActive) && inWorld_ && foreground == GetCurrentProcessId() &&
                  !Read(state.visible) && !Read(state.screenOpen) &&
                  env->CallBooleanMethod(player, alive_) &&
                  !env->CallBooleanMethod(player, spectator_);
    AimAngles rotation{};
    if (inWorld_)
        rotation = {env->CallFloatMethod(player, yaw_), env->CallFloatMethod(player, pitch_)};
    AimAngles user{WrapAimAngle(rotation.yaw - written_.yaw), rotation.pitch - written_.pitch};
    bool continuous = active && baseline_ && seconds > 0 && seconds <= .15 && user.Length() < 35;
    if (GetTickCount64() - mouseAt_.load(std::memory_order_relaxed) > 60)
        user = {};
    if (continuous)
        motion_.Observe(user, seconds);
    else
        motion_.BreakObservation();
    baseline_ = active;
    written_ = rotation;
    Write(state.aimUserMotion, continuous ? LONG(std::lround(user.Length() * 100000)) : 0);
    Write(state.aimSamples, LONG(std::min<uint64_t>(motion_.Samples(), LONG_MAX)));
    Write(state.aimLoss, LONG(std::lround(motion_.Loss() * 1000000)));
    Write(state.aimLearnedSpeed, LONG(std::lround(motion_.LearnedSpeed() * 1000)));
    if (inWorld_ && Read(state.features.aimCircle) &&
        (Read(state.features.aimAssist) || circleOpacity_ > .001f))
        Projection(env, client);
    if (!continuous || !Read(state.features.aimAssist) || Read(state.features.aimFov) == 0 ||
        Read(state.features.aimDistance) == 0 || Read(state.features.aimTargets) == 0) {
        ResetTarget(env, state);
    } else {
        if (revision_ != Read(state.configRevision)) {
            ResetTarget(env, state);
            revision_ = Read(state.configRevision);
        }
        jobject eye = env->CallObjectMethod(player, eye_);
        AimVector origin = Vector(env, eye);
        env->DeleteLocalRef(eye);
        if (std::chrono::duration<double>(now - scanAt_).count() >= 1.0 / 30) {
            Scan(env, world, player, origin, rotation, state);
            scanAt_ = now;
        }
        jobject target = target_ ? env->NewLocalRef(target_) : nullptr;
        bool valid = target && env->CallBooleanMethod(target, alive_);
        if (valid) {
            AimBounds box = Bounds(env, target);
            double range = Read(state.features.aimDistance) * .1;
            int pointMode = Read(state.features.aimPoint);
            AimVector position = pointMode == 2 ? center_.Step(box, seconds) : Point(box, point_);
            bool inside =
                pointMode == 1 && AimRayIntersects(origin, AimDirection(rotation), box, range);
            Write(state.aimInside, inside ? 1 : 0);
            if (pointMode == 1 && !inside) {
                auto direction = AimDirection(rotation);
                double distance = Distance(origin, position);
                position =
                    Closest({origin.x + direction.x * distance, origin.y + direction.y * distance,
                             origin.z + direction.z * distance},
                            box);
            }
            valid =
                Distance(origin, Closest(origin, box)) <= range &&
                AimConeAngle(rotation, origin, position) <= Read(state.features.aimFov) * .5 &&
                (Read(state.features.aimWalls) || Visible(env, world, player, origin, position));
            if (valid && !inside) {
                AimAngles desired = AimRotation(origin, position);
                AimAngles error{WrapAimAngle(desired.yaw - rotation.yaw),
                                desired.pitch - rotation.pitch};
                AimMode aimMode = AimMode(Read(state.features.aimMode));
                AimSpeedRange speed =
                    aimMode == AimMode::Normal
                        ? AimSpeedRange{double(Read(state.features.aimNormalYawMinimum)),
                                        double(Read(state.features.aimNormalYawMaximum)),
                                        double(Read(state.features.aimNormalPitchMinimum)),
                                        double(Read(state.features.aimNormalPitchMaximum))}
                        : AimSpeedRange{double(Read(state.features.aimYawMinimum)),
                                        double(Read(state.features.aimYawMaximum)),
                                        double(Read(state.features.aimPitchMinimum)),
                                        double(Read(state.features.aimPitchMaximum))};
                auto correction = motion_.Step(error, user, seconds, aimMode,
                                               Read(state.features.aimStrength) * .01, speed,
                                               Read(state.features.aimNormalSmooth) * .01,
                                               Read(state.features.aimNormalCurve) * .01);
                correction.pitch =
                    std::clamp(correction.pitch, -90 - rotation.pitch, 90 - rotation.pitch);
                if (correction.Length() > .000001 && !env->ExceptionCheck()) {
                    env->CallVoidMethod(player, turn_, correction.yaw / .15,
                                        correction.pitch / .15);
                    written_ = {env->CallFloatMethod(player, yaw_),
                                env->CallFloatMethod(player, pitch_)};
                    InterlockedIncrement(&state.aimCorrections);
                }
            } else {
                motion_.Stop();
            }
        }
        if (!valid) {
            motion_.Stop();
            Write(state.aimInside, 0);
            if (target_)
                ResetTarget(env, state);
        }
        env->DeleteLocalRef(target);
    }
    env->DeleteLocalRef(world);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        InterlockedIncrement(&state.aimError);
        baseline_ = false;
        ResetTarget(env, state);
    }
    Write(state.aimMicros, LONG(std::chrono::duration_cast<std::chrono::microseconds>(
                                    std::chrono::steady_clock::now() - now)
                                    .count()));
}
void AimAssist::Draw(SharedState& state, ImVec2 frame) {
    bool show = ready_ && inWorld_ && Read(state.features.aimAssist) &&
                Read(state.features.aimCircle) && !Read(state.screenOpen);
    circleOpacity_ += ((show ? 1.f : 0.f) - circleOpacity_) *
                      -std::expm1(-std::min(ImGui::GetIO().DeltaTime, .1f) * 18);
    double fov = Read(state.features.aimFov);
    double radius = fov > 0 && fov < 180
                        ? frame.y * .5 * projectionY_ * std::tan(fov * std::numbers::pi / 360)
                        : 0;
    Write(state.aimCircleRadius, LONG(std::lround(std::min(radius, 100000.0))));
    if (circleOpacity_ < .001f || radius < .5 || radius > std::hypot(frame.x, frame.y) * .5)
        return;
    auto* draw = ImGui::GetBackgroundDrawList();
    draw->AddCircle({frame.x * .5f, frame.y * .5f}, float(radius),
                    IM_COL32(255, 255, 255, int(235 * circleOpacity_)), 0, 1.f);
}
void AimAssist::Release(JNIEnv* env) {
    for (jobject reference : {static_cast<jobject>(world_), static_cast<jobject>(player_),
                              static_cast<jobject>(target_)})
        if (reference)
            env->DeleteWeakGlobalRef(reference);
    for (jobject reference : {collider_, fluidNone_, miss_, static_cast<jobject>(matrixBuffer_)})
        if (reference)
            env->DeleteGlobalRef(reference);
    for (jclass type : classes_)
        env->DeleteGlobalRef(type);
    classes_.clear();
    world_ = player_ = target_ = nullptr;
    collider_ = fluidNone_ = miss_ = nullptr;
    matrixBuffer_ = nullptr;
    motion_ = AimMotion{};
    ready_ = baseline_ = inWorld_ = false;
}
void AimAssist::MouseMessage(UINT message, LPARAM value) {
    bool moved = false;
    if (message == WM_INPUT) {
        RAWINPUT input{};
        UINT size = sizeof(input);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(value), RID_INPUT, &input, &size,
                            sizeof(RAWINPUTHEADER)) != UINT(-1) &&
            input.header.dwType == RIM_TYPEMOUSE)
            moved = input.data.mouse.lLastX != 0 || input.data.mouse.lLastY != 0;
    }
    if (message == WM_MOUSEMOVE) {
        moved = mousePosition_ != value;
        mousePosition_ = value;
    }
    if (moved)
        mouseAt_.store(GetTickCount64(), std::memory_order_relaxed);
}
}
