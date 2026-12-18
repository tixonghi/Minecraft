#include "no_delay.hpp"
#include <algorithm>

namespace leon {
bool NoDelay::Prepare(JNIEnv* env, jclass minecraft, SharedState&) {
    cooldown_ = env->GetFieldID(minecraft, "rightClickDelay", "I");
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return false;
    }
    tick_ = env->GetFieldID(minecraft, "clientTickCount", "J");
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return false;
    }
    return cooldown_ && tick_;
}
void NoDelay::Apply(JNIEnv* env, jobject client, SharedState& state) {
    if (!cooldown_ || !tick_)
        return;
    if (Read(state.noDelayEnabled)) {
        jlong current = env->GetLongField(client, tick_);
        jint delay = env->GetIntField(client, cooldown_);
        if (delay > 0) {
            vanillaDelay_ = delay;
            vanillaTick_ = current;
        }
        applied_ = true;
        env->SetIntField(client, cooldown_, 0);
        Write(state.noDelayValue, 0);
        if (previousTick_ >= 0 && current > previousTick_)
            InterlockedExchangeAdd(&state.noDelayTicks, LONG(current - previousTick_));
        previousTick_ = current;
    } else {
        Restore(env, client);
        previousTick_ = -1;
    }
    Write(state.itemUseDelay, env->GetIntField(client, cooldown_));
}
void NoDelay::Restore(JNIEnv* env, jobject client) {
    if (!applied_ || !cooldown_ || !tick_)
        return;
    jlong tick = env->GetLongField(client, tick_);
    jint remaining = jint(std::max<jlong>(0, vanillaDelay_ - (tick - vanillaTick_)));
    if (remaining > env->GetIntField(client, cooldown_))
        env->SetIntField(client, cooldown_, remaining);
    applied_ = false;
    vanillaDelay_ = 0;
}
}
