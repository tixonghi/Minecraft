#include "telemetry.hpp"
#include <jvmti.h>

namespace leon {
bool Telemetry::Connect() {
    HMODULE jvm = GetModuleHandleW(L"jvm.dll");
    if (!jvm)
        return false;
    using GetVMs = jint(JNICALL*)(JavaVM**, jsize, jsize*);
    auto getVMs = reinterpret_cast<GetVMs>(GetProcAddress(jvm, "JNI_GetCreatedJavaVMs"));
    jsize count = 0;
    if (!getVMs || getVMs(&vm_, 1, &count) != JNI_OK || count == 0)
        return false;
    jint status = vm_->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_8);
    if (status == JNI_EDETACHED) {
        JavaVMAttachArgs arguments{JNI_VERSION_1_8, const_cast<char*>("LeonWare telemetry"),
                                   nullptr};
        status = vm_->AttachCurrentThreadAsDaemon(reinterpret_cast<void**>(&env_), &arguments);
        attached_ = status == JNI_OK;
    }
    if (status != JNI_OK)
        return false;
    jvmtiEnv* tooling = nullptr;
    if (vm_->GetEnv(reinterpret_cast<void**>(&tooling), JVMTI_VERSION_1_2) != JNI_OK)
        return false;
    jint classCount = 0;
    jclass* classes = nullptr;
    if (tooling->GetLoadedClasses(&classCount, &classes) == JVMTI_ERROR_NONE) {
        for (jint index = 0; index < classCount; ++index) {
            char* signature = nullptr;
            if (tooling->GetClassSignature(classes[index], &signature, nullptr) ==
                JVMTI_ERROR_NONE) {
                if (strcmp(signature, "Lnet/minecraft/client/Minecraft;") == 0)
                    minecraft_ = static_cast<jclass>(env_->NewGlobalRef(classes[index]));
                tooling->Deallocate(reinterpret_cast<unsigned char*>(signature));
            }
            env_->DeleteLocalRef(classes[index]);
        }
        tooling->Deallocate(reinterpret_cast<unsigned char*>(classes));
    }
    tooling->DisposeEnvironment();
    if (!minecraft_)
        return false;
    instance_ =
        env_->GetStaticMethodID(minecraft_, "getInstance", "()Lnet/minecraft/client/Minecraft;");
    if (env_->ExceptionCheck()) {
        env_->ExceptionClear();
        return false;
    }
    user_ = env_->GetMethodID(minecraft_, "getUser", "()Lnet/minecraft/client/User;");
    if (env_->ExceptionCheck()) {
        env_->ExceptionClear();
        return false;
    }
    fps_ = env_->GetMethodID(minecraft_, "getFps", "()I");
    if (env_->ExceptionCheck()) {
        env_->ExceptionClear();
        return false;
    }
    return instance_ && user_ && fps_;
}
bool Telemetry::Sample(SharedState& state) {
    if (!env_ || !minecraft_ || !instance_ || !user_ || !fps_)
        return false;
    if (env_->PushLocalFrame(8) != JNI_OK) {
        env_->ExceptionClear();
        return false;
    }
    bool valid = false;
    jobject client = env_->CallStaticObjectMethod(minecraft_, instance_);
    if (client && !env_->ExceptionCheck()) {
        jobject user = env_->CallObjectMethod(client, user_);
        if (user && !env_->ExceptionCheck()) {
            if (!name_) {
                jclass userClass = env_->GetObjectClass(user);
                name_ = env_->GetMethodID(userClass, "getName", "()Ljava/lang/String;");
            }
            if (name_ && !env_->ExceptionCheck()) {
                auto name = static_cast<jstring>(env_->CallObjectMethod(user, name_));
                if (name && !env_->ExceptionCheck()) {
                    const char* text = env_->GetStringUTFChars(name, nullptr);
                    if (text) {
                        strncpy_s(state.playerName, text, _TRUNCATE);
                        env_->ReleaseStringUTFChars(name, text);
                        valid = true;
                    }
                }
            }
        }
        if (!env_->ExceptionCheck())
            Write(state.gameFps, env_->CallIntMethod(client, fps_));
    }
    if (env_->ExceptionCheck()) {
        env_->ExceptionClear();
        valid = false;
    }
    env_->PopLocalFrame(nullptr);
    Write(state.telemetryValid, valid ? 1 : 0);
    return valid;
}
void Telemetry::Disconnect() {
    if (env_ && minecraft_)
        env_->DeleteGlobalRef(minecraft_);
    minecraft_ = nullptr;
    if (vm_ && attached_)
        vm_->DetachCurrentThread();
    env_ = nullptr;
    vm_ = nullptr;
    attached_ = false;
}
}
