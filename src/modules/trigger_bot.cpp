#include "trigger_bot.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string_view>

namespace leon {
jclass TriggerBot::Load(JNIEnv* env, jobject loader, jmethodID load, const char* name) {
    if (env->ExceptionCheck())
        return nullptr;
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
bool TriggerBot::Prepare(JNIEnv* env, jclass minecraft, jclass bridge) {
    if (env->PushLocalFrame(64) != JNI_OK)
        return false;
    minecraft_ = static_cast<jclass>(env->NewGlobalRef(minecraft));
    bridge_ = static_cast<jclass>(env->NewGlobalRef(bridge));
    auto classType = env->FindClass("java/lang/Class");
    auto loaderType = env->FindClass("java/lang/ClassLoader");
    auto loaderMethod = env->GetMethodID(classType, "getClassLoader", "()Ljava/lang/ClassLoader;");
    auto load = env->GetMethodID(loaderType, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    jobject loader = env->CallObjectMethod(minecraft, loaderMethod);
    auto entity = Load(env, loader, load, "net.minecraft.world.entity.Entity");
    auto world = Load(env, loader, load, "net.minecraft.world.level.Level");
    auto local = Load(env, loader, load, "net.minecraft.client.player.LocalPlayer");
    auto clientInput = Load(env, loader, load, "net.minecraft.client.player.ClientInput");
    auto input = Load(env, loader, load, "net.minecraft.world.entity.player.Input");
    auto component = Load(env, loader, load, "net.minecraft.network.chat.Component");
    auto hit = Load(env, loader, load, "net.minecraft.world.phys.HitResult");
    auto hitType = Load(env, loader, load, "net.minecraft.world.phys.HitResult$Type");
    auto block = Load(env, loader, load, "net.minecraft.world.level.ClipContext$Block");
    auto fluid = Load(env, loader, load, "net.minecraft.world.level.ClipContext$Fluid");
    auto hand = Load(env, loader, load, "net.minecraft.world.InteractionHand");
    auto gui = Load(env, loader, load, "net.minecraft.client.gui.Gui");
    living_ = Load(env, loader, load, "net.minecraft.world.entity.LivingEntity");
    playerClass_ = Load(env, loader, load, "net.minecraft.world.entity.player.Player");
    animal_ = Load(env, loader, load, "net.minecraft.world.entity.animal.Animal");
    mob_ = Load(env, loader, load, "net.minecraft.world.entity.Mob");
    vectorClass_ = Load(env, loader, load, "net.minecraft.world.phys.Vec3");
    boxClass_ = Load(env, loader, load, "net.minecraft.world.phys.AABB");
    clipClass_ = Load(env, loader, load, "net.minecraft.world.level.ClipContext");
    blockPosition_ = Load(env, loader, load, "net.minecraft.core.BlockPos");
    door_ = Load(env, loader, load, "net.minecraft.world.level.block.DoorBlock");
    trapdoor_ = Load(env, loader, load, "net.minecraft.world.level.block.TrapDoorBlock");
    auto state = Load(env, loader, load, "net.minecraft.world.level.block.state.BlockState");
    auto shape = Load(env, loader, load, "net.minecraft.world.phys.shapes.VoxelShape");
    if (!env->ExceptionCheck() && clipClass_) {
        auto list = env->FindClass("java/util/List");
        blockPositionConstructor_ = env->GetMethodID(blockPosition_, "<init>", "(III)V");
        blockState_ = env->GetMethodID(
            world, "getBlockState",
            "(Lnet/minecraft/core/BlockPos;)Lnet/minecraft/world/level/block/state/BlockState;");
        block_ = env->GetMethodID(state, "getBlock", "()Lnet/minecraft/world/level/block/Block;");
        blockShape_ = env->GetMethodID(clipClass_, "getBlockShape",
                                       "(Lnet/minecraft/world/level/block/state/BlockState;Lnet/"
                                       "minecraft/world/level/BlockGetter;Lnet/minecraft/core/"
                                       "BlockPos;)Lnet/minecraft/world/phys/shapes/VoxelShape;");
        shapeClip_ =
            env->GetMethodID(shape, "clip",
                             "(Lnet/minecraft/world/phys/Vec3;Lnet/minecraft/world/phys/Vec3;Lnet/"
                             "minecraft/core/BlockPos;)Lnet/minecraft/world/phys/BlockHitResult;");
        instance_ =
            env->GetStaticMethodID(minecraft, "getInstance", "()Lnet/minecraft/client/Minecraft;");
        level_ =
            env->GetFieldID(minecraft, "level", "Lnet/minecraft/client/multiplayer/ClientLevel;");
        gameMode_ = env->GetFieldID(minecraft, "gameMode",
                                    "Lnet/minecraft/client/multiplayer/MultiPlayerGameMode;");
        gui_ = env->GetFieldID(minecraft, "gui", "Lnet/minecraft/client/gui/Gui;");
        screen_ = env->GetMethodID(gui, "screen", "()Lnet/minecraft/client/gui/screens/Screen;");
        fallDistance_ = env->GetFieldID(entity, "fallDistance", "D");
        tick_ = env->GetFieldID(entity, "tickCount", "I");
        input_ = env->GetFieldID(local, "input", "Lnet/minecraft/client/player/ClientInput;");
        sprintSynced_ = env->GetFieldID(local, "wasSprinting", "Z");
        keyPresses_ =
            env->GetFieldID(clientInput, "keyPresses", "Lnet/minecraft/world/entity/player/Input;");
        jumping_ = env->GetMethodID(input, "jump", "()Z");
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
        size_ = env->GetMethodID(list, "size", "()I");
        get_ = env->GetMethodID(list, "get", "(I)Ljava/lang/Object;");
        bounds_ = env->GetMethodID(entity, "getBoundingBox", "()Lnet/minecraft/world/phys/AABB;");
        eye_ = env->GetMethodID(entity, "getEyePosition", "(F)Lnet/minecraft/world/phys/Vec3;");
        view_ = env->GetMethodID(entity, "getViewVector", "(F)Lnet/minecraft/world/phys/Vec3;");
        alive_ = env->GetMethodID(entity, "isAlive", "()Z");
        spectator_ = env->GetMethodID(entity, "isSpectator", "()Z");
        invisible_ = env->GetMethodID(entity, "isInvisible", "()Z");
        name_ = env->GetMethodID(entity, "getName", "()Lnet/minecraft/network/chat/Component;");
        string_ = env->GetMethodID(component, "getString", "()Ljava/lang/String;");
        id_ = env->GetMethodID(entity, "getId", "()I");
        using_ = env->GetMethodID(living_, "isUsingItem", "()Z");
        strength_ = env->GetMethodID(playerClass_, "getAttackStrengthScale", "(F)F");
        ground_ = env->GetMethodID(entity, "onGround", "()Z");
        movement_ =
            env->GetMethodID(entity, "getDeltaMovement", "()Lnet/minecraft/world/phys/Vec3;");
        climbable_ = env->GetMethodID(living_, "onClimbable", "()Z");
        water_ = env->GetMethodID(entity, "isInWater", "()Z");
        restricted_ = env->GetMethodID(playerClass_, "isMobilityRestricted", "()Z");
        passenger_ = env->GetMethodID(entity, "isPassenger", "()Z");
        sprinting_ = env->GetMethodID(entity, "isSprinting", "()Z");
        setSprint_ = env->GetMethodID(entity, "setSprinting", "(Z)V");
        canSprint_ = env->GetMethodID(local, "canStartSprinting", "()Z");
        canCrit_ = env->GetMethodID(playerClass_, "canCriticalAttack",
                                    "(Lnet/minecraft/world/entity/Entity;)Z");
        attack_ = env->GetStaticMethodID(
            bridge_, "performAttack", "(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;)Z");
        swing_ = env->GetMethodID(living_, "swing", "(Lnet/minecraft/world/InteractionHand;)V");
        const char* axes[]{"x", "y", "z"};
        const char* coordinates[]{"minX", "minY", "minZ", "maxX", "maxY", "maxZ"};
        for (unsigned index = 0; index < 3; ++index)
            vector_[index] = env->GetFieldID(vectorClass_, axes[index], "D");
        for (unsigned index = 0; index < 6; ++index)
            box_[index] = env->GetFieldID(boxClass_, coordinates[index], "D");
        auto constant = [&](jclass type, const char* name, const char* signature) {
            return env->NewGlobalRef(
                env->GetStaticObjectField(type, env->GetStaticFieldID(type, name, signature)));
        };
        collider_ = constant(block, "COLLIDER", "Lnet/minecraft/world/level/ClipContext$Block;");
        fluidNone_ = constant(fluid, "NONE", "Lnet/minecraft/world/level/ClipContext$Fluid;");
        miss_ = constant(hitType, "MISS", "Lnet/minecraft/world/phys/HitResult$Type;");
        mainHand_ = constant(hand, "MAIN_HAND", "Lnet/minecraft/world/InteractionHand;");
    }
    ready_ = !env->ExceptionCheck() && mainHand_ && canCrit_ && canSprint_ && attack_;
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->PopLocalFrame(nullptr);
    return ready_;
}
AimVector TriggerBot::Vector(JNIEnv* env, jobject value) const {
    return {env->GetDoubleField(value, vector_[0]), env->GetDoubleField(value, vector_[1]),
            env->GetDoubleField(value, vector_[2])};
}
AimBounds TriggerBot::Bounds(JNIEnv* env, jobject entity) const {
    jobject box = env->CallObjectMethod(entity, bounds_);
    AimBounds result{{env->GetDoubleField(box, box_[0]), env->GetDoubleField(box, box_[1]),
                      env->GetDoubleField(box, box_[2])},
                     {env->GetDoubleField(box, box_[3]), env->GetDoubleField(box, box_[4]),
                      env->GetDoubleField(box, box_[5])}};
    env->DeleteLocalRef(box);
    return result;
}
bool TriggerBot::Friend(JNIEnv* env, jobject entity, const SharedState& state) const {
    jobject component = env->CallObjectMethod(entity, name_);
    auto name = static_cast<jstring>(env->CallObjectMethod(component, string_));
    const char* value = env->GetStringUTFChars(name, nullptr);
    bool found = false;
    if (value) {
        std::string_view names(state.friends, strnlen_s(state.friends, sizeof(state.friends)));
        while (!names.empty()) {
            size_t end = names.find('\n');
            auto entry = names.substr(0, end);
            if (entry.size() == strlen(value) &&
                _strnicmp(entry.data(), value, entry.size()) == 0) {
                found = true;
                break;
            }
            if (end == std::string_view::npos)
                break;
            names.remove_prefix(end + 1);
        }
        env->ReleaseStringUTFChars(name, value);
    }
    env->DeleteLocalRef(name);
    env->DeleteLocalRef(component);
    return found;
}
bool TriggerBot::Visible(JNIEnv* env, jobject world, jobject player, AimVector eye, jobject target,
                         bool doors) const {
    AimBounds bounds = Bounds(env, target);
    double centerX = (bounds.minimum.x + bounds.maximum.x) * .5;
    double centerZ = (bounds.minimum.z + bounds.maximum.z) * .5;
    double middle = (bounds.minimum.y + bounds.maximum.y) * .5;
    jobject head = env->CallObjectMethod(target, eye_, 1.f);
    AimVector points[]{{centerX, middle, centerZ},
                       Vector(env, head),
                       {centerX, bounds.minimum.y + .1, centerZ},
                       {bounds.minimum.x + .05, middle, bounds.minimum.z + .05},
                       {bounds.maximum.x - .05, middle, bounds.minimum.z + .05},
                       {bounds.minimum.x + .05, middle, bounds.maximum.z - .05},
                       {bounds.maximum.x - .05, middle, bounds.maximum.z - .05},
                       {bounds.minimum.x + .05, bounds.minimum.y + .1, bounds.minimum.z + .05},
                       {bounds.maximum.x - .05, bounds.minimum.y + .1, bounds.maximum.z - .05}};
    env->DeleteLocalRef(head);
    jobject from = env->NewObject(vectorClass_, vectorConstructor_, eye.x, eye.y, eye.z);
    bool visible = false;
    for (AimVector point : points) {
        jobject to = env->NewObject(vectorClass_, vectorConstructor_, point.x, point.y, point.z);
        jobject context =
            env->NewObject(clipClass_, clipConstructor_, from, to, collider_, fluidNone_, player);
        jobject hit = env->CallObjectMethod(world, clip_, context);
        jobject type = hit ? env->CallObjectMethod(hit, hitType_) : nullptr;
        visible = type && env->IsSameObject(type, miss_);
        if (!visible && doors && !env->ExceptionCheck())
            visible = DoorPath(env, world, context, from, to, eye, point);
        env->DeleteLocalRef(type);
        env->DeleteLocalRef(hit);
        env->DeleteLocalRef(context);
        env->DeleteLocalRef(to);
        if (visible || env->ExceptionCheck())
            break;
    }
    env->DeleteLocalRef(from);
    return visible;
}
bool TriggerBot::DoorPath(JNIEnv* env, jobject world, jobject context, jobject from, jobject to,
                          AimVector start, AimVector end) const {
    const double origin[]{start.x, start.y, start.z}, destination[]{end.x, end.y, end.z};
    int cell[3]{}, last[3]{}, step[3]{};
    double next[3]{}, interval[3]{};
    for (unsigned axis = 0; axis < 3; ++axis) {
        double delta = destination[axis] - origin[axis];
        double first = origin[axis] - delta * 1e-7;
        double finish = destination[axis] + delta * 1e-7;
        cell[axis] = int(std::floor(first));
        last[axis] = int(std::floor(finish));
        step[axis] = delta > 0 ? 1 : delta < 0 ? -1 : 0;
        interval[axis] =
            step[axis] ? 1.0 / std::abs(finish - first) : std::numeric_limits<double>::infinity();
        next[axis] = step[axis] > 0   ? (cell[axis] + 1.0 - first) * interval[axis]
                     : step[axis] < 0 ? (first - cell[axis]) * interval[axis]
                                      : std::numeric_limits<double>::infinity();
    }
    for (unsigned count = 0; count < 128 && !env->ExceptionCheck(); ++count) {
        jobject position =
            env->NewObject(blockPosition_, blockPositionConstructor_, cell[0], cell[1], cell[2]);
        jobject state = env->CallObjectMethod(world, blockState_, position);
        jobject block = state ? env->CallObjectMethod(state, block_) : nullptr;
        bool collided = false;
        if (block && !env->IsInstanceOf(block, door_) && !env->IsInstanceOf(block, trapdoor_)) {
            jobject shape = env->CallObjectMethod(context, blockShape_, state, world, position);
            jobject hit =
                shape ? env->CallObjectMethod(shape, shapeClip_, from, to, position) : nullptr;
            collided = hit != nullptr;
            env->DeleteLocalRef(hit);
            env->DeleteLocalRef(shape);
        }
        env->DeleteLocalRef(block);
        env->DeleteLocalRef(state);
        env->DeleteLocalRef(position);
        if (collided || env->ExceptionCheck())
            return false;
        if (cell[0] == last[0] && cell[1] == last[1] && cell[2] == last[2])
            return true;
        unsigned axis =
            next[0] < next[1] ? (next[0] < next[2] ? 0 : 2) : (next[1] < next[2] ? 1 : 2);
        cell[axis] += step[axis];
        next[axis] += interval[axis];
    }
    return false;
}
jobject TriggerBot::Target(JNIEnv* env, jobject world, jobject player, SharedState& state) const {
    double reach = Read(state.features.triggerReach) * .1;
    jobject eyeObject = env->CallObjectMethod(player, eye_, 1.f);
    jobject viewObject = env->CallObjectMethod(player, view_, 1.f);
    AimVector eye = Vector(env, eyeObject), view = Vector(env, viewObject);
    env->DeleteLocalRef(eyeObject);
    env->DeleteLocalRef(viewObject);
    jobject query = env->NewObject(boxClass_, boxConstructor_, eye.x - reach, eye.y - reach,
                                   eye.z - reach, eye.x + reach, eye.y + reach, eye.z + reach);
    jobject entities = env->CallObjectMethod(world, entities_, player, query);
    int size = entities ? env->CallIntMethod(entities, size_) : 0;
    double closest = reach;
    jobject best = nullptr;
    bool validBest = false;
    bool synchronize = Read(state.features.triggerAimFilters) && Read(state.features.aimAssist);
    for (int index = 0; index < size && !env->ExceptionCheck(); ++index) {
        jobject entity = env->CallObjectMethod(entities, get_, index);
        bool living = env->IsInstanceOf(entity, living_);
        bool isPlayer = env->IsInstanceOf(entity, playerClass_);
        if (!env->CallBooleanMethod(entity, alive_) || env->CallBooleanMethod(entity, spectator_)) {
            env->DeleteLocalRef(entity);
            continue;
        }
        double distance = TriggerRayDistance(eye, view, Bounds(env, entity), reach);
        if (distance < 0 || distance > closest) {
            env->DeleteLocalRef(entity);
            continue;
        }
        bool allowed = living && (!isPlayer || !Friend(env, entity, state));
        if (allowed && synchronize) {
            bool animal = env->IsInstanceOf(entity, animal_);
            int category = isPlayer ? 1 : animal ? 2 : env->IsInstanceOf(entity, mob_) ? 4 : 0;
            allowed = (Read(state.features.aimTargets) & category) != 0 &&
                      (!(Read(state.features.aimIgnore) & 1) ||
                       !env->CallBooleanMethod(entity, invisible_));
        }
        if (!allowed && isPlayer && Read(state.features.triggerPlayers)) {
            env->DeleteLocalRef(entity);
            continue;
        }
        env->DeleteLocalRef(best);
        best = entity;
        closest = distance;
        validBest = allowed;
    }
    env->DeleteLocalRef(entities);
    env->DeleteLocalRef(query);
    if (best && (!validBest || (!Read(state.features.triggerWalls) &&
                                !Visible(env, world, player, eye, best,
                                         Read(state.features.triggerDoors) != 0)))) {
        env->DeleteLocalRef(best);
        best = nullptr;
    }
    return best;
}
bool TriggerBot::CriticalEnvironment(JNIEnv* env, jobject player) const {
    return !env->CallBooleanMethod(player, climbable_) && !env->CallBooleanMethod(player, water_) &&
           !env->CallBooleanMethod(player, restricted_) &&
           !env->CallBooleanMethod(player, passenger_);
}
bool TriggerBot::RequiresCritical(JNIEnv* env, jobject player, int mode) const {
    if (mode != 0)
        return mode == 1;
    if (!CriticalEnvironment(env, player))
        return false;
    jobject input = env->GetObjectField(player, input_);
    jobject keys = input ? env->GetObjectField(input, keyPresses_) : nullptr;
    bool jumping = keys && env->CallBooleanMethod(keys, jumping_);
    env->DeleteLocalRef(keys);
    env->DeleteLocalRef(input);
    return jumping || !env->CallBooleanMethod(player, ground_);
}
bool TriggerBot::FallingCritical(JNIEnv* env, jobject player) const {
    if (env->GetDoubleField(player, fallDistance_) <= 0 ||
        env->CallBooleanMethod(player, ground_) || !CriticalEnvironment(env, player))
        return false;
    jobject movement = env->CallObjectMethod(player, movement_);
    bool falling = Vector(env, movement).y <= 0;
    env->DeleteLocalRef(movement);
    return falling;
}
void TriggerBot::RestoreSprint(JNIEnv* env, jobject player) {
    if (restore_ && env->CallBooleanMethod(player, canSprint_))
        env->CallVoidMethod(player, setSprint_, JNI_TRUE);
    restore_ = false;
}
void TriggerBot::Cancel(JNIEnv*) {
    restore_ = false;
    attackTick_ = movementTick_ = dropSprintTick_ = -1;
    rhythm_.Reset();
}
void TriggerBot::Tick(JNIEnv* env, jobject player, int phase, SharedState& state) {
    if (!ready_ || !player || env->PushLocalFrame(96) != JNI_OK)
        return;
    auto started = std::chrono::steady_clock::now();
    jobject client = env->CallStaticObjectMethod(minecraft_, instance_);
    jobject world = env->GetObjectField(client, level_);
    bool changed = !env->IsSameObject(player_, player) || !env->IsSameObject(world_, world);
    if (changed) {
        Cancel(env);
        air_.Reset();
        if (player_)
            env->DeleteWeakGlobalRef(player_);
        if (world_)
            env->DeleteWeakGlobalRef(world_);
        player_ = env->NewWeakGlobalRef(player);
        world_ = world ? env->NewWeakGlobalRef(world) : nullptr;
    }
    if (revision_ != Read(state.configRevision)) {
        Cancel(env);
        revision_ = Read(state.configRevision);
    }
    jobject gui = env->GetObjectField(client, gui_);
    jobject screen = gui ? env->CallObjectMethod(gui, screen_) : nullptr;
    jobject mode = env->GetObjectField(client, gameMode_);
    DWORD foreground = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    bool active = !Read(state.freeCamActive) && Read(state.features.triggerBot) &&
                  !Read(state.visible) && !screen && world && mode &&
                  foreground == GetCurrentProcessId() && !Read(state.swapSlowed) &&
                  env->CallBooleanMethod(player, alive_) &&
                  !env->CallBooleanMethod(player, spectator_) &&
                  (!Read(state.features.triggerUsing) || !env->CallBooleanMethod(player, using_));
    int tick = env->GetIntField(player, tick_);
    bool ground = env->CallBooleanMethod(player, ground_);
    double now = std::chrono::duration<double, std::milli>(started.time_since_epoch()).count();
    air_.Observe(ground, now, Read(state.features.hitAirMinimum),
                 Read(state.features.hitAirMaximum));
    if (!active) {
        Cancel(env);
        Write(state.triggerTarget, -1);
        Write(state.triggerPhase, 0);
    } else if (phase == 0 && attackTick_ != tick) {
        attackTick_ = tick;
        dropSprintTick_ = -1;
        jobject target = Target(env, world, player, state);
        Write(state.triggerTarget, target ? env->CallIntMethod(target, id_) : -1);
        bool legacy = Read(state.features.triggerVersion) == 1;
        int criticalMode = Read(state.features.triggerCriticals);
        bool critical = !legacy && criticalMode != 2 && FallingCritical(env, player);
        bool criticalRequired = !legacy && RequiresCritical(env, player, criticalMode);
        bool canHit = target && (!criticalRequired || critical);
        bool hit = false;
        if (canHit && rhythm_.Ready(legacy, env->CallFloatMethod(player, strength_, .5f), critical,
                                    Read(state.features.triggerCpsMinimum),
                                    Read(state.features.triggerCpsMaximum),
                                    Read(state.features.triggerRandom))) {
            bool sprinting = env->CallBooleanMethod(player, sprinting_);
            bool syncedSprinting = env->GetBooleanField(player, sprintSynced_);
            if (critical && (sprinting || syncedSprinting)) {
                if (Read(state.features.triggerSprint))
                    dropSprintTick_ = tick;
            } else if ((!criticalRequired || env->CallBooleanMethod(player, canCrit_, target)) &&
                       air_.Allowed(!legacy && Read(state.features.triggerRandomHits) != 0, ground,
                                    now, env->CallFloatMethod(player, strength_, .5f),
                                    (!criticalRequired || critical) && !sprinting &&
                                        !syncedSprinting,
                                    Read(state.features.hitEarly))) {
                bool performed =
                    env->CallStaticBooleanMethod(bridge_, attack_, mode, player, target);
                if (performed)
                    env->CallVoidMethod(player, swing_, mainHand_);
                if (performed && !env->ExceptionCheck()) {
                    InterlockedIncrement(&state.triggerAttacks);
                    if (critical)
                        InterlockedIncrement(&state.triggerCriticalHits);
                    rhythm_.Hit(ground && Read(state.features.triggerRandomHits) != 0,
                                Read(state.features.hitGroundMinimum) * .001,
                                Read(state.features.hitGroundMaximum) * .001);
                    hit = true;
                }
            }
        } else if (!target)
            rhythm_.Reset();
        Write(state.triggerPhase, hit ? 1 : 0);
        InterlockedIncrement(&state.triggerTicks);
    } else if (phase == 1 && movementTick_ != tick) {
        movementTick_ = tick;
        bool drop = false;
        if (dropSprintTick_ == tick && Read(state.features.triggerSprint) &&
            Read(state.features.triggerVersion) == 0 &&
            Read(state.features.triggerCriticals) != 2 && FallingCritical(env, player) &&
            env->CallFloatMethod(player, strength_, .5f) >= rhythm_.Threshold(true)) {
            jobject target = Target(env, world, player, state);
            if (target && env->CallBooleanMethod(player, sprinting_)) {
                env->CallVoidMethod(player, setSprint_, JNI_FALSE);
                restore_ = true;
                drop = true;
                InterlockedIncrement(&state.triggerSprintDrops);
            }
        }
        dropSprintTick_ = -1;
        if (!drop)
            RestoreSprint(env, player);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        Write(state.triggerError, 1);
        Cancel(env);
    }
    Write(state.triggerMicros, LONG(std::chrono::duration_cast<std::chrono::microseconds>(
                                        std::chrono::steady_clock::now() - started)
                                        .count()));
    env->PopLocalFrame(nullptr);
}
void TriggerBot::Release(JNIEnv* env) {
    Cancel(env);
    for (jobject value : {static_cast<jobject>(minecraft_), static_cast<jobject>(bridge_),
                          collider_, fluidNone_, miss_, mainHand_})
        if (value)
            env->DeleteGlobalRef(value);
    for (jobject value : {static_cast<jobject>(player_), static_cast<jobject>(world_)})
        if (value)
            env->DeleteWeakGlobalRef(value);
    for (jclass type : classes_)
        env->DeleteGlobalRef(type);
    classes_.clear();
    minecraft_ = nullptr;
    player_ = world_ = nullptr;
    ready_ = false;
}
}
