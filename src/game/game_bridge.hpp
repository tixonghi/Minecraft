#pragma once
#include "common.hpp"
#include "trigger_bot.hpp"
#include "native_features.hpp"
#include "scene_features.hpp"
#include <array>
#include <atomic>
#include <jni.h>
#include <jvmti.h>

namespace leon {
class GameBridge {
  public:
    bool Prepare(JNIEnv* env, jclass minecraft, HMODULE module, SharedState& state);
    void Update(JNIEnv* env, SharedState& state);
    jobjectArray Describe(JNIEnv* env, jobject player) const;
    jobjectArray DroppedItems(JNIEnv* env) const;
    jstring DroppedName(JNIEnv* env, jobject item) const;
    void* VulkanPresent(JNIEnv* env) const;
    void Release(JNIEnv* env);
    void StopCombat(JNIEnv* env);
    std::vector<NetworkBox> NetworkBoxes() const {
        return features_.Boxes();
    }
    bool Ready() const {
        return ready_;
    }

  private:
    static void JNICALL NativeTick(JNIEnv* env, jclass type, jobject player, jint phase);
    static std::atomic<GameBridge*> active_;
    SharedState* state_ = nullptr;
    TriggerBot trigger_;
    NativeFeatures features_;
    SceneFeatures scene_;
    static jint JNICALL NativeFeature(JNIEnv* env, jclass, jobject value, jobject extra, jint kind);
    jmethodID nativeEvents_ = nullptr;
    bool natives_ = false;
    static void JNICALL Transform(jvmtiEnv* tooling, JNIEnv* env, jclass type, jobject loader,
                                  const char* name, jobject domain, jint length,
                                  const unsigned char* bytes, jint* newLength,
                                  unsigned char** newBytes);
    jvmtiEnv* tooling_ = nullptr;
    jclass bridge_ = nullptr;
    std::array<jclass, 9> targets_{};
    std::array<jfieldID, 6> fields_{};
    std::array<jfieldID, 3> metrics_{};
    jmethodID describe_ = nullptr, reset_ = nullptr;
    jmethodID droppedItems_ = nullptr, droppedName_ = nullptr;
    bool ready_ = false;
    bool transforming_ = false;
    unsigned transformed_ = 0;
    std::string bridgeName_;
    jintArray options_ = nullptr;
    jobjectArray items_ = nullptr;
    jfieldID actionBits_ = nullptr, menuOpen_ = nullptr, friends_ = nullptr;
    jfieldID actionPulses_ = nullptr;
    jint previousActionBits_ = 0;
    jfieldID message_ = nullptr, messageSequence_ = nullptr, friendChanges_ = nullptr;
    jfieldID swapActions_ = nullptr, pearlThrows_ = nullptr;
    jmethodID poll_ = nullptr, slowed_ = nullptr, configLoaded_ = nullptr;
    std::array<jint, 128> sentOptions_{};
    std::array<std::string, 3> sentItems_{};
    std::string sentFriends_;
    jint seenMessage_ = 0, seenFriends_ = 0;
    bool synchronized_ = false;
    LONG configLoads_ = 0;
};
}
