#pragma once
#include "common.hpp"
#include "trigger_logic.hpp"
#include <jni.h>

namespace leon {
class TriggerBot {
  public:
    bool Prepare(JNIEnv* env, jclass minecraft, jclass bridge);
    void Tick(JNIEnv* env, jobject player, int phase, SharedState& state);
    void Cancel(JNIEnv* env);
    void Release(JNIEnv* env);

  private:
    jclass Load(JNIEnv* env, jobject loader, jmethodID load, const char* name);
    AimVector Vector(JNIEnv* env, jobject value) const;
    AimBounds Bounds(JNIEnv* env, jobject entity) const;
    bool Friend(JNIEnv* env, jobject entity, const SharedState& state) const;
    bool Visible(JNIEnv* env, jobject world, jobject player, AimVector eye, jobject target,
                 bool doors) const;
    bool DoorPath(JNIEnv* env, jobject world, jobject context, jobject from, jobject to,
                  AimVector start, AimVector end) const;
    jobject Target(JNIEnv* env, jobject world, jobject player, SharedState& state) const;
    bool CriticalEnvironment(JNIEnv* env, jobject player) const;
    bool RequiresCritical(JNIEnv* env, jobject player, int mode) const;
    bool FallingCritical(JNIEnv* env, jobject player) const;
    void RestoreSprint(JNIEnv* env, jobject player);
    std::vector<jclass> classes_;
    jclass bridge_ = nullptr;
    jclass blockPosition_ = nullptr, door_ = nullptr, trapdoor_ = nullptr;
    jmethodID blockPositionConstructor_ = nullptr, blockState_ = nullptr, block_ = nullptr;
    jmethodID blockShape_ = nullptr, shapeClip_ = nullptr;
    jclass minecraft_ = nullptr, living_ = nullptr, playerClass_ = nullptr;
    jclass animal_ = nullptr, mob_ = nullptr, vectorClass_ = nullptr, clipClass_ = nullptr;
    jclass boxClass_ = nullptr;
    jobject collider_ = nullptr, fluidNone_ = nullptr, miss_ = nullptr, mainHand_ = nullptr;
    jweak player_ = nullptr, world_ = nullptr;
    jfieldID level_ = nullptr, gameMode_ = nullptr, gui_ = nullptr, fallDistance_ = nullptr,
             tick_ = nullptr;
    jfieldID input_ = nullptr, keyPresses_ = nullptr, sprintSynced_ = nullptr;
    jfieldID vector_[3]{}, box_[6]{};
    jmethodID instance_ = nullptr, screen_ = nullptr, entities_ = nullptr, size_ = nullptr,
              get_ = nullptr;
    jmethodID boxConstructor_ = nullptr, vectorConstructor_ = nullptr, clipConstructor_ = nullptr;
    jmethodID bounds_ = nullptr, eye_ = nullptr, view_ = nullptr, alive_ = nullptr,
              spectator_ = nullptr;
    jmethodID invisible_ = nullptr, name_ = nullptr, string_ = nullptr, id_ = nullptr;
    jmethodID clip_ = nullptr, hitType_ = nullptr, using_ = nullptr, strength_ = nullptr;
    jmethodID ground_ = nullptr, movement_ = nullptr, climbable_ = nullptr, water_ = nullptr;
    jmethodID restricted_ = nullptr, passenger_ = nullptr, sprinting_ = nullptr,
              setSprint_ = nullptr;
    jmethodID canSprint_ = nullptr, canCrit_ = nullptr, attack_ = nullptr, swing_ = nullptr;
    jmethodID jumping_ = nullptr;
    TriggerAirTiming air_;
    TriggerRhythm rhythm_{unsigned(GetTickCount64())};
    LONG revision_ = -1;
    int attackTick_ = -1, movementTick_ = -1, dropSprintTick_ = -1;
    bool restore_ = false, ready_ = false;
};
}
