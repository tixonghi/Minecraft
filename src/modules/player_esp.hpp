#pragma once
#include "common.hpp"
#include "imgui.h"
#include "name_tags.hpp"
#include <array>
#include <jni.h>

namespace leon {
class PlayerEsp {
  public:
    bool Prepare(JNIEnv* env, jclass minecraft);
    void Draw(SharedState& state, ImVec2 frame);
    void Release(JNIEnv* env);
    void InitializeGraphics(HMODULE module, GameBridge* bridge, ImFont* font);
    void ShutdownGraphics();

  private:
    JavaVM* vm_ = nullptr;
    jclass minecraft_ = nullptr;
    std::vector<jclass> classes_;
    jfloatArray matrixBuffer_ = nullptr;
    jmethodID instance_ = nullptr, renderState_ = nullptr, deltaTracker_ = nullptr;
    jmethodID partialTick_ = nullptr, players_ = nullptr, size_ = nullptr, get_ = nullptr;
    jmethodID bounds_ = nullptr, matrixGet_ = nullptr;
    jfieldID level_ = nullptr, localPlayer_ = nullptr, renderer_ = nullptr;
    jfieldID levelState_ = nullptr, camera_ = nullptr, cameraPosition_ = nullptr;
    jfieldID projection_ = nullptr, view_ = nullptr, cameraReady_ = nullptr;
    std::array<jfieldID, 3> vector_{};
    std::array<jfieldID, 3> previous_{};
    std::array<jmethodID, 3> position_{};
    std::array<jfieldID, 6> box_{};
    bool ready_ = false;
    double averageMicros_ = 0;
    float opacity_ = 0.f;
    float hitBoxOpacity_ = 0.f;
    NameTags nameTags_;
    GameBridge* bridge_ = nullptr;
    struct DroppedItem {
        jweak entity = nullptr;
        std::string name;
    };
    std::vector<DroppedItem> dropped_;
    jweak itemWorld_ = nullptr;
    ULONGLONG itemSample_ = 0;
    jmethodID alive_ = nullptr;
    void ClearItems(JNIEnv* env);
    jclass Load(JNIEnv* env, jobject loader, jmethodID load, const char* name);
    bool ReadFrame(JNIEnv* env, SharedState& state, ImVec2 frame);
};
}
