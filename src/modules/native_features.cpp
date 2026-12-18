#include "native_features.hpp"
#include "settings.hpp"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace leon {
bool NativeFeatures::Prepare(JNIEnv* env, jclass bridge, SharedState& state) {
    state_ = &state;
    bridge_ = static_cast<jclass>(env->NewGlobalRef(bridge));
    entityData_ = env->GetStaticMethodID(bridge_, "entityData", "(Ljava/lang/Object;)[D");
    entityName_ =
        env->GetStaticMethodID(bridge_, "entityName", "(Ljava/lang/Object;)Ljava/lang/String;");
    entityType_ =
        env->GetStaticMethodID(bridge_, "entityType", "(Ljava/lang/Object;)Ljava/lang/String;");
    frame_ = env->GetStaticMethodID(bridge_, "featureFrame", "(Ljava/lang/Object;D)[D");
    living_ = env->GetStaticMethodID(bridge_, "livingEntity", "(Ljava/lang/Object;)Z");
    currentWorld_ = env->GetStaticMethodID(bridge_, "currentWorld", "()Ljava/lang/Object;");
    sameWorld_ =
        env->GetStaticMethodID(bridge_, "sameWorld", "(Ljava/lang/Object;Ljava/lang/Object;)Z");
    action_ = env->GetStaticMethodID(bridge_, "featureAction", "(IIZ)Z");
    held_ = env->GetStaticMethodID(bridge_, "heldItem", "()Ljava/lang/String;");
    findItem_ = env->GetStaticMethodID(bridge_, "findBoundItem", "(Ljava/lang/String;)I");
    replay_ = env->GetStaticMethodID(bridge_, "replayPacket", "(Ljava/lang/Object;Z)V");
    packetData_ = env->GetStaticMethodID(bridge_, "packetData", "(Ljava/lang/Object;)[D");
    selected_ = env->GetStaticMethodID(bridge_, "selectedSlot", "()I");
    boundAt_ = env->GetStaticMethodID(bridge_, "boundItemAt", "(ILjava/lang/String;)Z");
    snapshot_ = env->GetStaticMethodID(bridge_, "swapSnapshot", "(II)Ljava/lang/Object;");
    restore_ = env->GetStaticMethodID(bridge_, "restoreSwap", "(IILjava/lang/Object;)Z");
    return !env->ExceptionCheck() && action_ && packetData_;
}
std::string NativeFeatures::Text(JNIEnv* env, jobject value) const {
    if (!value || env->ExceptionCheck())
        return {};
    const char* chars = env->GetStringUTFChars(static_cast<jstring>(value), nullptr);
    std::string result = chars ? chars : "";
    if (chars)
        env->ReleaseStringUTFChars(static_cast<jstring>(value), chars);
    return result;
}
std::vector<double> NativeFeatures::Data(JNIEnv* env, jobject value, jmethodID method) const {
    auto array = static_cast<jdoubleArray>(env->CallStaticObjectMethod(bridge_, method, value));
    std::vector<double> result;
    if (array && !env->ExceptionCheck()) {
        result.resize(env->GetArrayLength(array));
        env->GetDoubleArrayRegion(array, 0, jsize(result.size()), result.data());
    }
    if (array)
        env->DeleteLocalRef(array);
    return result;
}
bool NativeFeatures::Friend(JNIEnv* env, jobject entity) const {
    if (!entity)
        return false;
    jobject name = env->CallStaticObjectMethod(bridge_, entityName_, entity);
    auto value = Text(env, name);
    env->DeleteLocalRef(name);
    std::string_view names(state_->friends, strnlen_s(state_->friends, sizeof(state_->friends)));
    while (!names.empty()) {
        auto end = names.find('\n');
        auto entry = names.substr(0, end);
        if (entry.size() == value.size() &&
            _strnicmp(entry.data(), value.data(), value.size()) == 0)
            return true;
        if (end == std::string_view::npos)
            break;
        names.remove_prefix(end + 1);
    }
    return false;
}
bool NativeFeatures::Action(JNIEnv* env, int operation, int slot, bool legit) const {
    return env->CallStaticBooleanMethod(bridge_, action_, operation, slot, jboolean(legit));
}
void NativeFeatures::Flush(JNIEnv* env, std::deque<Packet>& queue, bool deliver, ULONGLONG before) {
    while (!queue.empty() && queue.front().time <= before) {
        Packet packet = queue.front();
        queue.pop_front();
        env->CallStaticVoidMethod(bridge_, replay_, packet.event, jboolean(deliver));
        if (deliver && packet.kind == 10 && std::isfinite(packet.x)) {
            sent_ = {packet.x, packet.y, packet.z};
            fakePosition_ = true;
        }
        env->DeleteGlobalRef(packet.event);
    }
    Write(state_->backtrackQueued, LONG(inbound_.size()));
    Write(state_->fakeLagQueued, LONG(outbound_.size()));
}
void NativeFeatures::ClearTarget(JNIEnv* env, bool deliver) {
    Flush(env, inbound_, deliver);
    if (target_)
        env->DeleteWeakGlobalRef(target_);
    target_ = nullptr;
    targetId_ = -1;
}
void NativeFeatures::RestoreItem(JNIEnv* env, bool valid) {
    if (valid && usePhase_ != UsePhase::Idle) {
        if (swapped_ &&
            !env->CallStaticBooleanMethod(bridge_, restore_, sourceSlot_, useSlot_, swapSnapshot_))
            Notify(*state_, "Предметы перемещены вручную: возврат отменён");
        if (previousSlot_ >= 0)
            Action(env, 1, previousSlot_, useLegit_);
    }
    if (useReserved_)
        Action(env, 5);
    usePhase_ = UsePhase::Idle;
    previousSlot_ = useSlot_ = sourceSlot_ = useIndex_ = -1;
    swapped_ = useReserved_ = false;
    useItem_.clear();
    if (swapSnapshot_)
        env->DeleteGlobalRef(swapSnapshot_);
    swapSnapshot_ = nullptr;
}
void NativeFeatures::RestoreAxe(JNIEnv* env, int selected) {
    if (axePrevious_ >= 0 && (selected < 0 || selected == axeSelected_))
        Action(env, 1, axePrevious_);
    axePrevious_ = axeSelected_ = -1;
}
void NativeFeatures::Cancel(JNIEnv* env, bool deliver) {
    if (!state_ || !bridge_)
        return;
    Write(state_->itemBindPulses, 0);
    bool valid =
        player_ && world_ && env->CallStaticBooleanMethod(bridge_, sameWorld_, player_, world_);
    RestoreItem(env, valid);
    if (valid)
        RestoreAxe(env, env->CallStaticIntMethod(bridge_, selected_));
    else
        axePrevious_ = axeSelected_ = -1;
    ClearTarget(env, deliver && valid);
    Flush(env, outbound_, deliver && valid);
    fakeActive_ = false;
    fakePosition_ = false;
    lastAttackTick_ = -1;
    {
        std::lock_guard lock(boxesMutex_);
        boxes_.clear();
    }
}
void NativeFeatures::InventoryTick(JNIEnv* env, const std::vector<double>& frame,
                                   bool acceptsInput) {
    auto& options = state_->features;
    int selected = int(frame[2]);
    bool valid = frame[3] != 0;
    int request = InterlockedExchange(&state_->itemBindRequest, 0) - 1;
    if (request >= 0 && request < 10) {
        jobject held = env->CallStaticObjectMethod(bridge_, held_);
        auto item = Text(env, held);
        env->DeleteLocalRef(held);
        if (item.empty())
            Notify(*state_, "Возьмите предмет в основную руку");
        else {
            bool duplicate = false;
            for (const auto& binding : state_->itemBindings)
                duplicate |= item == binding.item;
            if (duplicate)
                Notify(*state_, "Этот предмет уже добавлен");
            else {
                strcpy_s(state_->itemBindings[request].item, item.c_str());
                Write(state_->itemBindings[request].key, 0);
                InterlockedIncrement(&state_->configRevision);
                Notify(*state_, "Предмет добавлен. Назначьте кнопку");
            }
        }
    }
    bool usingBind = usePhase_ != UsePhase::Idle;
    if (usingBind && (!Read(options.binds) || !acceptsInput || !valid ||
                      useItem_ != state_->itemBindings[useIndex_].item)) {
        RestoreItem(env, true);
        selected = env->CallStaticIntMethod(bridge_, selected_);
        usingBind = false;
    }
    if (usingBind && tick_ != useTick_) {
        useTick_ = tick_;
        if (usePhase_ == UsePhase::Prepare) {
            if (sourceSlot_ >= 9) {
                jobject snapshot =
                    env->CallStaticObjectMethod(bridge_, snapshot_, sourceSlot_, useSlot_);
                swapSnapshot_ = snapshot ? env->NewGlobalRef(snapshot) : nullptr;
                env->DeleteLocalRef(snapshot);
                if (!swapSnapshot_) {
                    RestoreItem(env, true);
                    return;
                }
                swapped_ = Action(env, 2, sourceSlot_ + useSlot_ * 64);
                if (!swapped_) {
                    RestoreItem(env, true);
                    return;
                }
            }
            Action(env, 1, useSlot_, useLegit_);
            usePhase_ = UsePhase::Use;
        } else if (usePhase_ == UsePhase::Use) {
            jstring id = env->NewStringUTF(useItem_.c_str());
            bool ready = env->CallStaticBooleanMethod(bridge_, boundAt_, useSlot_, id) &&
                         selected == (useLegit_ ? useSlot_ : previousSlot_);
            env->DeleteLocalRef(id);
            if (!ready) {
                RestoreItem(env, true);
                return;
            }
            if (Action(env, 3))
                InterlockedIncrement(&state_->bindsUses);
            usePhase_ = UsePhase::Restore;
        } else {
            RestoreItem(env, true);
            selected = env->CallStaticIntMethod(bridge_, selected_);
        }
    }
    bool wantsShield = Read(options.shieldBreak) && acceptsInput && valid && frame[6] >= 0 &&
                       frame[5] >= 0 && usePhase_ == UsePhase::Idle;
    if (!wantsShield)
        RestoreAxe(env, selected);
    else {
        int axe = int(frame[5]);
        if (axePrevious_ < 0)
            axePrevious_ = selected;
        axeSelected_ = axe;
        if (selected != axe)
            Action(env, 1, axe);
        else if (Read(options.shieldAttack) && frame[4] >= .9 && tick_ != lastAttackTick_ &&
                 !Read(state_->swapSlowed) && Action(env, 6))
            InterlockedIncrement(&state_->shieldAttacks);
    }
    LONG pulses = InterlockedExchange(&state_->itemBindPulses, 0);
    for (unsigned index = 0; index < keys_.size(); ++index) {
        auto& binding = state_->itemBindings[index];
        LONG key = Read(binding.key);
        bool down = key && (GetAsyncKeyState(key) & 0x8000);
        bool pressed = (pulses & (1 << index)) || (down && !keys_[index]);
        keys_[index] = down;
        if (!pressed || !Read(options.binds) || !binding.item[0] || !valid || !acceptsInput ||
            usePhase_ != UsePhase::Idle || Read(state_->swapSlowed))
            continue;
        jstring id = env->NewStringUTF(binding.item);
        int source = env->CallStaticIntMethod(bridge_, findItem_, id);
        env->DeleteLocalRef(id);
        if (source < 0) {
            Notify(*state_, "Предмет не найден в инвентаре");
            continue;
        }
        RestoreAxe(env, selected);
        previousSlot_ = selected;
        sourceSlot_ = source;
        useSlot_ = source < 9 ? source : selected > 4 ? 0 : 8;
        useLegit_ = Read(options.bindsLegit) != 0;
        useIndex_ = int(index);
        useItem_ = binding.item;
        usePhase_ = UsePhase::Prepare;
        useTick_ = tick_;
        useReserved_ = Action(env, Read(options.bindsBypass) ? 4 : 7);
        Write(state_->swapSlowed, useReserved_ ? 1 : 0);
    }
}
void NativeFeatures::UpdateBoxes(JNIEnv* env, const std::vector<double>& frame) {
    std::vector<NetworkBox> boxes;
    auto add = [&](const double* bounds, const double* position, const double* reference,
                   unsigned color) {
        NetworkBox box;
        for (unsigned axis = 0; axis < 3; ++axis) {
            double offset = position[axis] - reference[axis];
            box.minimum[axis] = bounds[axis] + offset;
            box.maximum[axis] = bounds[axis + 3] + offset;
        }
        box.color = color;
        boxes.push_back(box);
    };
    if (Read(state_->features.backtrack) && Read(state_->features.backtrackRender) && target_) {
        auto data = Data(env, target_, entityData_);
        if (data.size() == 11 && data[1]) {
            add(data.data() + 5, real_.data(), data.data() + 2, 0xff5555ff);
            double distance = 0;
            for (unsigned axis = 0; axis < 3; ++axis)
                distance += std::pow(real_[axis] - data[axis + 2], 2);
            if (distance > .01)
                add(data.data() + 5, data.data() + 2, data.data() + 2, 0xffff9955);
        }
    }
    if (fakeActive_ && fakePosition_ && Read(state_->features.fakeLagRender))
        add(frame.data() + 10, sent_.data(), frame.data() + 7, 0xff5555ff);
    std::lock_guard lock(boxesMutex_);
    boxes_ = std::move(boxes);
}
std::vector<NetworkBox> NativeFeatures::Boxes() const {
    std::lock_guard lock(boxesMutex_);
    return boxes_;
}
void NativeFeatures::Tick(JNIEnv* env, jobject player, int phase) {
    if (!bridge_ || !player || (phase != 3 && phase != 2))
        return;
    if (env->PushLocalFrame(64) != JNI_OK)
        return;
    jobject world = env->CallStaticObjectMethod(bridge_, currentWorld_);
    bool changed = !env->IsSameObject(player_, player) || !env->IsSameObject(world_, world);
    if (changed) {
        Cancel(env, false);
        if (player_)
            env->DeleteWeakGlobalRef(player_);
        if (world_)
            env->DeleteWeakGlobalRef(world_);
        player_ = env->NewWeakGlobalRef(player);
        world_ = world ? env->NewWeakGlobalRef(world) : nullptr;
        inventoryTick_ = -1;
    }
    live_ = world != nullptr;
    if (reset_ || loads_ != Read(state_->configLoads)) {
        Cancel(env, !changed);
        reset_ = false;
        loads_ = Read(state_->configLoads);
    }
    auto array = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
        bridge_, frame_, player, Read(state_->features.shieldReach) * .1));
    std::vector<double> frame;
    if (array && !env->ExceptionCheck()) {
        frame.resize(env->GetArrayLength(array));
        env->GetDoubleArrayRegion(array, 0, jsize(frame.size()), frame.data());
    }
    if (frame.size() == 16) {
        tick_ = int(frame[0]);
        playerId_ = int(frame[1]);
        if (phase == 3 && tick_ != inventoryTick_) {
            inventoryTick_ = tick_;
            DWORD foreground = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            bool input = foreground == GetCurrentProcessId() && !Read(state_->visible);
            InventoryTick(env, frame, input);
            ULONGLONG now = GetTickCount64();
            if (!Read(state_->features.backtrack))
                ClearTarget(env, true);
            else if (target_) {
                auto target = Data(env, target_, entityData_);
                if (target.size() != 11 || !target[1])
                    ClearTarget(env, true);
                else {
                    ULONGLONG delay = Read(state_->features.backtrackDelay);
                    Flush(env, inbound_, true, now > delay ? now - delay : 0);
                }
            }
            bool fake = Read(state_->features.fakeLag) && frame[3] != 0;
            if (!fake) {
                Flush(env, outbound_, true);
                fakeActive_ = false;
            } else if (!fakeActive_) {
                fakeSince_ = now;
                fakeActive_ = true;
                sent_ = {frame[7], frame[8], frame[9]};
                fakePosition_ = true;
            } else if (now - fakeSince_ >= ULONGLONG(Read(state_->features.fakeLagDelay))) {
                Flush(env, outbound_, true);
                fakeSince_ = now;
            }
        }
        UpdateBoxes(env, frame);
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        Write(state_->nativeFeatureError, 1);
        reset_ = true;
    }
    env->PopLocalFrame(nullptr);
}
int NativeFeatures::Event(JNIEnv* env, jobject value, jobject extra, int kind) {
    if (!state_ || !bridge_)
        return 0;
    auto& options = state_->features;
    if (kind == 11)
        return (targetId_ >= 0 && Read(options.backtrack)) || fakeActive_ || !inbound_.empty() ||
               !outbound_.empty();
    if (kind == 12)
        return fakeActive_ || !outbound_.empty();
    if (kind == 8) {
        reset_ = true;
        return 0;
    }
    if (kind == 9) {
        ClearTarget(env, false);
        Flush(env, outbound_, false);
        fakeActive_ = live_ = false;
        reset_ = true;
        return 0;
    }
    if (kind == 10)
        return Friend(env, value);
    if (kind == 2 || kind == 4 || kind == 5) {
        if (Read(options.noFriendDamage) && Friend(env, value))
            return 1;
        if (kind != 5 && Read(options.noInteract)) {
            if (Read(options.ignoreEntity))
                return 1;
            if (Read(options.ignoreInteract)) {
                jobject type = env->CallStaticObjectMethod(bridge_, entityType_, value);
                auto name = Text(env, type);
                env->DeleteLocalRef(type);
                if (kind == 2)
                    return name.ends_with("armor_stand");
                for (const char* blocked : {"item_frame", "armor_stand", "painting", "interaction",
                                            "shulker", "minecart", "chest_boat", "chest_raft"})
                    if (name.find(blocked) != std::string::npos)
                        return 1;
            }
        }
        if (kind == 5) {
            if (tick_ >= 0 && tick_ == lastAttackTick_)
                return 1;
            lastAttackTick_ = tick_;
            if (Read(options.backtrack) && env->CallStaticBooleanMethod(bridge_, living_, value)) {
                auto data = Data(env, value, entityData_);
                if (data.size() == 11 && int(data[0]) != targetId_) {
                    ClearTarget(env, true);
                    target_ = env->NewWeakGlobalRef(value);
                    targetId_ = int(data[0]);
                    std::copy_n(data.data() + 2, 3, real_.begin());
                    std::copy_n(data.data() + 5, 6, targetBounds_.begin());
                }
            }
        }
        return 0;
    }
    if (kind == 3) {
        if (!Read(options.noInteract) || !Read(options.ignoreInteract))
            return 0;
        auto id = Text(env, value);
        if (auto colon = id.find(':'); colon != std::string::npos)
            id.erase(0, colon + 1);
        for (const char* blocked : {"chest",
                                    "trapped_chest",
                                    "barrel",
                                    "furnace",
                                    "smoker",
                                    "blast_furnace",
                                    "anvil",
                                    "chipped_anvil",
                                    "damaged_anvil",
                                    "crafting_table",
                                    "crafter",
                                    "hopper",
                                    "jukebox",
                                    "note_block",
                                    "ender_chest",
                                    "dispenser",
                                    "dropper",
                                    "brewing_stand",
                                    "enchanting_table",
                                    "beacon",
                                    "grindstone",
                                    "loom",
                                    "cartography_table",
                                    "smithing_table",
                                    "stonecutter",
                                    "lectern",
                                    "composter",
                                    "respawn_anchor",
                                    "decorated_pot",
                                    "chiseled_bookshelf",
                                    "cake",
                                    "daylight_detector",
                                    "repeater",
                                    "comparator",
                                    "lever",
                                    "bell",
                                    "bee_nest",
                                    "beehive"})
            if (id == blocked)
                return 1;
        auto type = Text(env, extra);
        for (const char* blocked : {"ShulkerBox", "Fence", "Door", "Cauldron", "Bed", "Sign",
                                    "Beehive", "FlowerPot", "Bell"})
            if (type.find(blocked) != std::string::npos)
                return 1;
        return 0;
    }
    if ((kind == 6 || kind == 7) && value) {
        auto data = Data(env, value, packetData_);
        if (data.size() != 5)
            return 0;
        int type = int(data[0]), id = int(data[1]);
        ULONGLONG now = GetTickCount64();
        if (kind == 6) {
            if (type == 11 || type == 13 || type == 14 || type == 15 || !Read(options.fakeLag) ||
                !fakeActive_) {
                Flush(env, outbound_, true);
                fakeSince_ = now;
            } else if (type >= 10 && type <= 12 && Read(options.fakeLagDelay) > 0) {
                if (outbound_.size() >= 4096)
                    Flush(env, outbound_, true);
                outbound_.push_back(
                    {env->NewGlobalRef(value), now, type, data[2], data[3], data[4]});
                Write(state_->fakeLagQueued, LONG(outbound_.size()));
                return 1;
            }
            if (type == 10 && std::isfinite(data[2])) {
                sent_ = {data[2], data[3], data[4]};
                fakePosition_ = true;
            }
        } else {
            if (type == 23 || (type == 22 && id == playerId_ && Read(options.fakeLagKnockback))) {
                Flush(env, outbound_, true);
                fakeSince_ = now;
            }
            if (type == 24) {
                ClearTarget(env, true);
                Flush(env, outbound_, true);
                fakeSince_ = now;
            }
            if (live_ && Read(options.backtrack) && id == targetId_ && type >= 20 && type <= 22) {
                if (type == 20 || type == 21)
                    for (unsigned axis = 0; axis < 3; ++axis)
                        real_[axis] = (type == 20 ? real_[axis] : 0) + data[axis + 2];
                if (inbound_.size() >= 4096)
                    Flush(env, inbound_, true);
                inbound_.push_back(
                    {env->NewGlobalRef(value), now, type, data[2], data[3], data[4]});
                Write(state_->backtrackQueued, LONG(inbound_.size()));
                return 1;
            }
            if (!Read(options.backtrack))
                ClearTarget(env, true);
        }
    }
    return 0;
}
void NativeFeatures::Release(JNIEnv* env) {
    Cancel(env, true);
    for (jweak value : {player_, world_, target_})
        if (value)
            env->DeleteWeakGlobalRef(value);
    player_ = world_ = target_ = nullptr;
    if (bridge_)
        env->DeleteGlobalRef(bridge_);
    bridge_ = nullptr;
}
}
