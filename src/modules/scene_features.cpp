#include "scene_features.hpp"
#include "aim_motion.hpp"
#include <algorithm>
#include <bit>
#include <cmath>

namespace leon {
bool SceneFeatures::Prepare(JNIEnv* env, jclass bridge, SharedState& state) {
    state_ = &state;
    bridge_ = static_cast<jclass>(env->NewGlobalRef(bridge));
    frame_ = env->GetStaticMethodID(bridge, "sceneFrame", "()[D");
    action_ = env->GetStaticMethodID(bridge, "sceneAction", "(I[D)V");
    containers_ = env->GetStaticMethodID(bridge, "sceneContainers", "(DI)[D");
    use_ = env->GetStaticMethodID(bridge, "sceneUse", "(IIII)V");
    health_ = env->GetStaticMethodID(bridge, "healthData", "(Ljava/lang/Object;)[D");
    packet_ = env->GetStaticMethodID(bridge, "packetData", "(Ljava/lang/Object;)[D");
    replay_ = env->GetStaticMethodID(bridge, "replayPacket", "(Ljava/lang/Object;Z)V");
    reset_ = env->GetStaticMethodID(bridge, "sceneReset", "()V");
    resetLater_ = env->GetStaticMethodID(bridge, "sceneResetLater", "()V");
    loads_ = Read(state.configLoads);
    return !env->ExceptionCheck() && bridge_ && frame_ && action_ && containers_ && use_ &&
           health_ && packet_ && replay_ && reset_ && resetLater_;
}
void SceneFeatures::Action(JNIEnv* env, int operation, std::initializer_list<double> values) {
    auto array = env->NewDoubleArray(jsize(values.size()));
    if (!array)
        return;
    if (values.size())
        env->SetDoubleArrayRegion(array, 0, jsize(values.size()), values.begin());
    env->CallStaticVoidMethod(bridge_, action_, operation, array);
    env->DeleteLocalRef(array);
}
void SceneFeatures::Flush(JNIEnv* env, bool deliver, bool all) {
    auto now = GetTickCount64();
    while (!pending_.empty() && (all || pending_.front().ready <= now)) {
        auto entry = pending_.front();
        pending_.pop_front();
        env->CallStaticVoidMethod(bridge_, replay_, entry.event, jboolean(deliver));
        env->DeleteGlobalRef(entry.event);
    }
}
void SceneFeatures::Ghost(JNIEnv* env, const double* frame) {
    auto& options = state_->features;
    if (!Read(options.ghostHand)) {
        useDown_ = false;
        return;
    }
    bool pressed = frame[4] != 0;
    bool rising = pressed && !useDown_;
    useDown_ = pressed;
    if (!rising || frame[2] || Read(state_->visible) || free_ || !frame[13] || frame[14])
        return;
    auto values = static_cast<jdoubleArray>(env->CallStaticObjectMethod(
        bridge_, containers_, Read(options.ghostRange) * .1, jint(Read(options.ghostContainers))));
    if (!values)
        return;
    jsize count = env->GetArrayLength(values);
    std::vector<double> positions(size_t(count), 0);
    env->GetDoubleArrayRegion(values, 0, count, positions.data());
    env->DeleteLocalRef(values);
    AimVector eye{frame[5], frame[6], frame[7]};
    double angle = Read(options.ghostFov), best = -1;
    for (int index = 0; index + 2 < count; index += 3) {
        AimVector center{positions[index] + .5, positions[index + 1] + .5,
                         positions[index + 2] + .5};
        double candidate = AimConeAngle({frame[8], frame[9]}, eye, center);
        if (candidate <= angle) {
            angle = candidate;
            best = index;
        }
    }
    if (best < 0)
        return;
    auto index = size_t(best);
    const double difference[]{eye.y - positions[index + 1] - .5, eye.z - positions[index + 2] - .5,
                              eye.x - positions[index] - .5};
    int face = 0;
    double dot = -difference[0];
    const double dots[]{-difference[0], difference[0],  -difference[1],
                        difference[1],  -difference[2], difference[2]};
    for (int direction = 1; direction < 6; ++direction)
        if (dots[direction] > dot) {
            dot = dots[direction];
            face = direction;
        }
    env->CallStaticVoidMethod(bridge_, use_, jint(positions[index]), jint(positions[index + 1]),
                              jint(positions[index + 2]), jint(face));
    ghostTick_ = tick_;
}
void SceneFeatures::Tick(JNIEnv* env, jobject, int phase) {
    if (!bridge_ || !state_)
        return;
    if (phase == 0 || phase == 2) {
        if (free_) {
            Action(env, 6);
            Action(env, 3, {double(Read(state_->features.freeFreeze))});
        }
        return;
    }
    if (phase != 3)
        return;
    if (resetRequested_ || loads_ != Read(state_->configLoads)) {
        Cancel(env, false);
        resetRequested_ = false;
        loads_ = Read(state_->configLoads);
    }
    auto& options = state_->features;
    LONGLONG tint =
        Read(options.hitColor)
            ? LONGLONG((unsigned(std::lround((1000 - Read(options.hitColorAlpha)) * .255)) << 24) |
                       unsigned(Read(options.hitColorRgb)))
            : -1;
    if (tint != hitColor_) {
        Action(env, 8, {double(tint)});
        hitColor_ = tint;
    }
    if (!Read(options.ghostHand))
        useDown_ = false;
    if (!Read(options.inventoryMove) && !Read(options.freeCam) && !Read(options.ghostHand) &&
        !free_ && !inventory_ && pending_.empty())
        return;
    auto array = static_cast<jdoubleArray>(env->CallStaticObjectMethod(bridge_, frame_));
    if (!array)
        return;
    double frame[17]{};
    bool valid = env->GetArrayLength(array) == 17;
    if (valid)
        env->GetDoubleArrayRegion(array, 0, 17, frame);
    env->DeleteLocalRef(array);
    if (!valid || int(frame[0]) == tick_)
        return;
    tick_ = int(frame[0]);
    bool requested = Read(options.freeCam) && frame[13] != 0;
    if (requested != free_) {
        Action(env, requested ? 1 : 4);
        free_ = requested;
        Write(state_->freeCamActive, free_ ? 1 : 0);
    }
    if (free_) {
        int keys = !Read(state_->visible) && !frame[2] ? int(frame[3]) : 0;
        double forward = ((keys & 1) != 0) - ((keys & 2) != 0);
        double strafe = ((keys & 4) != 0) - ((keys & 8) != 0);
        double vertical = ((keys & 16) != 0) - ((keys & 32) != 0);
        double length = std::sqrt(forward * forward + strafe * strafe + vertical * vertical);
        double speed = Read(options.freeSpeed) * .05 * ((keys & 64) ? 2 : 1);
        double yaw = frame[8] * 3.141592653589793 / 180;
        if (length > 0)
            Action(env, 2,
                   {(-std::sin(yaw) * forward + std::cos(yaw) * strafe) * speed / length,
                    vertical * speed / length,
                    (std::cos(yaw) * forward + std::sin(yaw) * strafe) * speed / length});
        else
            Action(env, 2, {0, 0, 0});
        Action(env, 6);
        Action(env, 3, {double(Read(options.freeFreeze))});
    }
    bool enabled = Read(options.inventoryMove) && !free_;
    if (inventory_ && !enabled) {
        Flush(env, false, true);
        releaseAt_ = 0;
    }
    inventory_ = enabled;
    container_ = frame[1] != 0;
    moving_ = frame[16] || (int(frame[3]) & 31);
    Flush(env, true, false);
    Action(env, 7, {pending_.empty() && GetTickCount64() >= releaseAt_ ? 0.0 : 1.0});
    bool apply = enabled && (container_ || Read(state_->visible));
    Action(env, 5,
           {apply ? 1.0 : 0.0, double(Read(options.inventorySneak)),
            Read(options.inventoryRotate) ? Read(options.inventoryRotateSpeed) * .1 : 0.0,
            frame[15]});
    Ghost(env, frame);
}
jint SceneFeatures::Event(JNIEnv* env, jobject value, int kind) {
    if (!state_ || !bridge_)
        return Unhandled;
    auto& options = state_->features;
    if (kind == 13)
        return Read(options.inventoryMove) && Read(options.inventoryPortal);
    if (kind == 14 || kind == 15) {
        auto array =
            static_cast<jdoubleArray>(env->CallStaticObjectMethod(bridge_, health_, value));
        double data[3]{};
        if (!array)
            return 0;
        env->GetDoubleArrayRegion(array, 0, 3, data);
        env->DeleteLocalRef(array);
        double base = Read(options.fixHP) && std::isfinite(data[2]) ? data[2] : data[0];
        if (kind == 14 && (!Read(options.fixHP) || Read(options.fixAbsorption)))
            base += data[1];
        return std::bit_cast<jint>(float(base));
    }
    if (kind == 16 || kind == 17)
        return std::bit_cast<jint>(Read(options.aspectRatio) &&
                                           (kind == 16 || !Read(options.aspectHands))
                                       ? Read(options.aspectValue) * .01f
                                       : 0.f);
    if (kind == 19)
        return Read(options.ghostHand) && ghostTick_ >= 0 && ghostTick_ == tick_;
    if (kind == 11 && free_)
        return 1;
    if (kind == 8 || kind == 9) {
        resetRequested_ = true;
        Flush(env, false, true);
        env->CallStaticVoidMethod(bridge_, resetLater_);
        Write(state_->freeCamActive, 0);
        return Unhandled;
    }
    if (kind == 12)
        return Read(options.inventoryMove) || !pending_.empty() ||
                       (free_ && Read(options.freeFreeze))
                   ? 1
                   : Unhandled;
    if (kind != 6 && kind != 7)
        return Unhandled;
    auto array = static_cast<jdoubleArray>(env->CallStaticObjectMethod(bridge_, packet_, value));
    if (!array)
        return Unhandled;
    double data[5]{};
    env->GetDoubleArrayRegion(array, 0, 5, data);
    env->DeleteLocalRef(array);
    int type = int(data[0]);
    if (kind == 7) {
        if (type == 24 && free_) {
            Write(options.freeCam, 0);
            resetRequested_ = true;
        }
        return Unhandled;
    }
    if (free_ && Read(options.freeFreeze) && type == 10)
        return 2;
    bool delay = Read(options.inventoryMove) && moving_ &&
                 (type == 15 || (type == 14 && container_ && Read(options.inventoryMode)));
    if (!delay && pending_.empty())
        return Unhandled;
    if (type == 13) {
        Flush(env, true, true);
        return Unhandled;
    }
    if (!delay && type != 14 && type != 15)
        return Unhandled;
    if (pending_.size() >= 1024)
        Flush(env, true, true);
    auto ready = GetTickCount64() + (delay ? Read(options.inventoryDelay) : 0);
    if (!pending_.empty())
        ready = std::max(ready, pending_.back().ready);
    jobject reference = env->NewGlobalRef(value);
    if (!reference)
        return Unhandled;
    pending_.push_back({reference, ready});
    releaseAt_ = std::max(releaseAt_, ready + Read(options.inventoryFlush));
    return 1;
}
void SceneFeatures::Cancel(JNIEnv* env, bool deliver) {
    if (!bridge_)
        return;
    Flush(env, deliver, true);
    if (reset_)
        env->CallStaticVoidMethod(bridge_, reset_);
    free_ = false;
    inventory_ = false;
    moving_ = false;
    container_ = false;
    useDown_ = false;
    tick_ = ghostTick_ = -1;
    releaseAt_ = 0;
    hitColor_ = -1;
    if (state_)
        Write(state_->freeCamActive, 0);
}
void SceneFeatures::Release(JNIEnv* env) {
    Cancel(env, false);
    if (bridge_)
        env->DeleteGlobalRef(bridge_);
    bridge_ = nullptr;
    state_ = nullptr;
}
}
