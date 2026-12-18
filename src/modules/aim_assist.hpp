#pragma once
#include "aim_motion.hpp"
#include "common.hpp"
#include <atomic>
#include <chrono>
#include <imgui.h>
#include <jni.h>

namespace leon {
class AimAssist {
  public:
    bool Prepare(JNIEnv* env, jclass minecraft);
    void Frame(JNIEnv* env, jobject client, jobject player, SharedState& state);
    void Draw(SharedState& state, ImVec2 frame);
    void MouseMessage(UINT message, LPARAM value);
    void Release(JNIEnv* env);

  private:
    jclass Load(JNIEnv* env, jobject loader, jmethodID load, const char* name);
    AimVector Vector(JNIEnv* env, jobject value) const;
    AimBounds Bounds(JNIEnv* env, jobject entity) const;
    AimVector Point(AimBounds box, unsigned index) const;
    bool Visible(JNIEnv* env, jobject world, jobject player, AimVector eye, AimVector point) const;
    bool Friend(JNIEnv* env, jobject entity, const SharedState& state) const;
    void Scan(JNIEnv* env, jobject world, jobject player, AimVector eye, AimAngles rotation,
              SharedState& state);
    void ResetTarget(JNIEnv* env, SharedState& state);
    void Projection(JNIEnv* env, jobject client);
    std::vector<jclass> classes_;
    jclass playerClass_ = nullptr;
    jclass animalClass_ = nullptr;
    jclass mobClass_ = nullptr;
    jclass boxClass_ = nullptr;
    jclass vectorClass_ = nullptr;
    jclass clipClass_ = nullptr;
    jobject collider_ = nullptr;
    jobject fluidNone_ = nullptr;
    jobject miss_ = nullptr;
    jfloatArray matrixBuffer_ = nullptr;
    jweak world_ = nullptr;
    jweak player_ = nullptr;
    jweak target_ = nullptr;
    jfieldID level_ = nullptr;
    jfieldID renderer_ = nullptr;
    jfieldID levelState_ = nullptr;
    jfieldID camera_ = nullptr;
    jfieldID projection_ = nullptr;
    jfieldID vector_[3]{};
    jfieldID box_[6]{};
    jmethodID bounds_ = nullptr;
    jmethodID boxConstructor_ = nullptr;
    jmethodID vectorConstructor_ = nullptr;
    jmethodID clipConstructor_ = nullptr;
    jmethodID entities_ = nullptr;
    jmethodID listSize_ = nullptr;
    jmethodID listGet_ = nullptr;
    jmethodID entityId_ = nullptr;
    jmethodID alive_ = nullptr;
    jmethodID spectator_ = nullptr;
    jmethodID invisible_ = nullptr;
    jmethodID name_ = nullptr;
    jmethodID string_ = nullptr;
    jmethodID eye_ = nullptr;
    jmethodID yaw_ = nullptr;
    jmethodID pitch_ = nullptr;
    jmethodID turn_ = nullptr;
    jmethodID clip_ = nullptr;
    jmethodID hitType_ = nullptr;
    jmethodID renderState_ = nullptr;
    jmethodID matrixGet_ = nullptr;
    AimMotion motion_;
    AimCenterMotion center_{uint32_t(GetTickCount64())};
    AimAngles written_{};
    std::chrono::steady_clock::time_point previous_{};
    std::chrono::steady_clock::time_point scanAt_{};
    unsigned point_ = 0;
    LONG revision_ = -1;
    int targetId_ = -1;
    double projectionY_ = 1;
    float circleOpacity_ = 0;
    bool baseline_ = false;
    bool ready_ = false;
    bool inWorld_ = false;
    std::atomic<ULONGLONG> mouseAt_{0};
    LPARAM mousePosition_ = -1;
};
}
