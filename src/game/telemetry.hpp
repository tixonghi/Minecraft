#pragma once
#include "common.hpp"
#include <jni.h>

namespace leon {
class Telemetry {
  public:
    bool Connect();
    bool Sample(SharedState& state);
    void Disconnect();
    JNIEnv* Environment() const {
        return env_;
    }
    jclass ClientClass() const {
        return minecraft_;
    }

  private:
    JavaVM* vm_ = nullptr;
    JNIEnv* env_ = nullptr;
    jclass minecraft_ = nullptr;
    jmethodID instance_ = nullptr;
    jmethodID user_ = nullptr;
    jmethodID name_ = nullptr;
    jmethodID fps_ = nullptr;
    bool attached_ = false;
};
}
