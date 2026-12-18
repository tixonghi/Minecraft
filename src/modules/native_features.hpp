#pragma once
#include "common.hpp"
#include <array>
#include <deque>
#include <jni.h>
#include <mutex>

namespace leon {
class NativeFeatures {
  public:
    bool Prepare(JNIEnv* env, jclass bridge, SharedState& state);
    void Tick(JNIEnv* env, jobject player, int phase);
    int Event(JNIEnv* env, jobject value, jobject extra, int kind);
    void Cancel(JNIEnv* env, bool deliver);
    void Release(JNIEnv* env);
    std::vector<NetworkBox> Boxes() const;

  private:
    struct Packet {
        jobject event = nullptr;
        ULONGLONG time = 0;
        int kind = 0;
        double x = 0, y = 0, z = 0;
    };
    enum class UsePhase { Idle, Prepare, Use, Restore };
    std::string Text(JNIEnv* env, jobject value) const;
    std::vector<double> Data(JNIEnv* env, jobject value, jmethodID method) const;
    bool Friend(JNIEnv* env, jobject entity) const;
    bool Action(JNIEnv* env, int operation, int slot = 0, bool legit = true) const;
    void Flush(JNIEnv* env, std::deque<Packet>& queue, bool deliver,
               ULONGLONG before = ~ULONGLONG(0));
    void RestoreItem(JNIEnv* env, bool valid);
    void RestoreAxe(JNIEnv* env, int selected);
    void InventoryTick(JNIEnv* env, const std::vector<double>& frame, bool acceptsInput);
    void UpdateBoxes(JNIEnv* env, const std::vector<double>& frame);
    void ClearTarget(JNIEnv* env, bool deliver);
    SharedState* state_ = nullptr;
    jclass bridge_ = nullptr;
    jmethodID entityData_ = nullptr, entityName_ = nullptr, entityType_ = nullptr;
    jmethodID frame_ = nullptr, living_ = nullptr, currentWorld_ = nullptr, sameWorld_ = nullptr;
    jmethodID action_ = nullptr, held_ = nullptr, findItem_ = nullptr, replay_ = nullptr;
    jmethodID packetData_ = nullptr;
    jmethodID selected_ = nullptr, snapshot_ = nullptr, restore_ = nullptr;
    jmethodID boundAt_ = nullptr;
    jobject swapSnapshot_ = nullptr;
    jweak player_ = nullptr, world_ = nullptr, target_ = nullptr;
    std::deque<Packet> inbound_, outbound_;
    int targetId_ = -1, playerId_ = -1, tick_ = -1, inventoryTick_ = -1, lastAttackTick_ = -1;
    int axePrevious_ = -1, axeSelected_ = -1;
    LONG loads_ = -1;
    bool reset_ = false, live_ = false, fakeActive_ = false, fakePosition_ = false;
    ULONGLONG fakeSince_ = 0;
    std::array<double, 3> real_{}, sent_{};
    std::array<double, 6> targetBounds_{};
    UsePhase usePhase_ = UsePhase::Idle;
    int previousSlot_ = -1, useSlot_ = -1, sourceSlot_ = -1, useIndex_ = -1;
    bool useLegit_ = true, useReserved_ = false, swapped_ = false;
    int useTick_ = -1;
    std::string useItem_;
    std::array<bool, 10> keys_{};
    mutable std::mutex boxesMutex_;
    std::vector<NetworkBox> boxes_;
};
}
