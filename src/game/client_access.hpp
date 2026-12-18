#pragma once
#include "common.hpp"
#include "no_delay.hpp"
#include "game_bridge.hpp"
#include "aim_assist.hpp"
#include <atomic>
#include <jni.h>

namespace leon {
class ClientAccess {
  public:
    bool Prepare(JNIEnv* env, jclass minecraft, HMODULE module, SharedState& state);
    GameBridge& Bridge() {
        return bridge_;
    }
    void Frame(SharedState& state);
    void DrawAim(SharedState& state, ImVec2 frame);
    void MouseMessage(UINT message, LPARAM value);
    void ResetMouse(SharedState& state);
    void RestoreCooldown();
    void Release(JNIEnv* env);

  private:
    JNIEnv* Environment() const;
    void ResetMouse(JNIEnv* env, jobject client, SharedState& state);
    JavaVM* vm_ = nullptr;
    jclass minecraft_ = nullptr;
    jmethodID instance_ = nullptr;
    jfieldID mouse_ = nullptr;
    jfieldID player_ = nullptr;
    jfieldID gui_ = nullptr;
    jmethodID screen_ = nullptr;
    jmethodID ignore_ = nullptr;
    jfieldID deltaX_ = nullptr;
    jfieldID deltaY_ = nullptr;
    jmethodID yaw_ = nullptr;
    jmethodID pitch_ = nullptr;
    std::atomic<int> resetFrames_{0};
    NoDelay noDelay_;
    GameBridge bridge_;
    AimAssist aim_;
};
}
