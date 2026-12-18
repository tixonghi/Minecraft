#pragma once
#include "common.hpp"
#include <jni.h>
#include <deque>
#include <initializer_list>
#include <limits>

namespace leon {
class SceneFeatures {
  public:
    static constexpr jint Unhandled = std::numeric_limits<jint>::min();
    bool Prepare(JNIEnv* env, jclass bridge, SharedState& state);
    void Tick(JNIEnv* env, jobject player, int phase);
    jint Event(JNIEnv* env, jobject value, int kind);
    void Cancel(JNIEnv* env, bool deliver);
    void Release(JNIEnv* env);

  private:
    void Action(JNIEnv* env, int operation, std::initializer_list<double> values = {});
    void Flush(JNIEnv* env, bool deliver, bool all);
    void Ghost(JNIEnv* env, const double* frame);
    jclass bridge_ = nullptr;
    jmethodID frame_ = nullptr, action_ = nullptr, containers_ = nullptr, use_ = nullptr;
    jmethodID health_ = nullptr, packet_ = nullptr, replay_ = nullptr, reset_ = nullptr;
    jmethodID resetLater_ = nullptr;
    SharedState* state_ = nullptr;
    struct Pending {
        jobject event = nullptr;
        ULONGLONG ready = 0;
    };
    std::deque<Pending> pending_;
    ULONGLONG releaseAt_ = 0;
    LONG loads_ = 0;
    int tick_ = -1, ghostTick_ = -1;
    bool resetRequested_ = false, free_ = false, useDown_ = false, inventory_ = false;
    bool moving_ = false, container_ = false;
    LONGLONG hitColor_ = -1;
};
}
