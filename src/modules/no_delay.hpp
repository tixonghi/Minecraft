#pragma once
#include "common.hpp"
#include <jni.h>

namespace leon {
class NoDelay {
  public:
    bool Prepare(JNIEnv* env, jclass minecraft, SharedState& state);
    void Apply(JNIEnv* env, jobject client, SharedState& state);
    void Restore(JNIEnv* env, jobject client);

  private:
    jfieldID cooldown_ = nullptr;
    jfieldID tick_ = nullptr;
    jlong previousTick_ = -1;
    jint vanillaDelay_ = 0;
    jlong vanillaTick_ = 0;
    bool applied_ = false;
};
}
