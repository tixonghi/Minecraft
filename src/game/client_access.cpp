#include "client_access.hpp"
#include <cmath>

namespace leon {
bool ClientAccess::Prepare(JNIEnv* env, jclass minecraft, HMODULE module, SharedState& state) {
    if (!env || !minecraft || env->PushLocalFrame(32) != JNI_OK)
        return false;
    env->GetJavaVM(&vm_);
    minecraft_ = static_cast<jclass>(env->NewGlobalRef(minecraft));
    instance_ =
        env->GetStaticMethodID(minecraft, "getInstance", "()Lnet/minecraft/client/Minecraft;");
    mouse_ = env->GetFieldID(minecraft, "mouseHandler", "Lnet/minecraft/client/MouseHandler;");
    player_ = env->GetFieldID(minecraft, "player", "Lnet/minecraft/client/player/LocalPlayer;");
    gui_ = env->GetFieldID(minecraft, "gui", "Lnet/minecraft/client/gui/Gui;");
    jobject client = env->CallStaticObjectMethod(minecraft, instance_);
    jobject mouse = client ? env->GetObjectField(client, mouse_) : nullptr;
    if (client && gui_ && !env->ExceptionCheck()) {
        jobject gui = env->GetObjectField(client, gui_);
        if (gui) {
            jclass type = env->GetObjectClass(gui);
            screen_ =
                env->GetMethodID(type, "screen", "()Lnet/minecraft/client/gui/screens/Screen;");
        }
    }
    if (mouse && !env->ExceptionCheck()) {
        jclass type = env->GetObjectClass(mouse);
        ignore_ = env->GetMethodID(type, "setIgnoreFirstMove", "()V");
        deltaX_ = env->GetFieldID(type, "accumulatedDX", "D");
        deltaY_ = env->GetFieldID(type, "accumulatedDY", "D");
    }
    bool ready = !env->ExceptionCheck() && instance_ && mouse_ && ignore_ && deltaX_ && deltaY_;
    if (env->ExceptionCheck())
        env->ExceptionClear();
    Write(state.noDelayReady, noDelay_.Prepare(env, minecraft, state) ? 1 : -1);
    bridge_.Prepare(env, minecraft, module, state);
    Write(state.aimReady, aim_.Prepare(env, minecraft) ? 1 : -1);
    env->PopLocalFrame(nullptr);
    return ready;
}
JNIEnv* ClientAccess::Environment() const {
    JNIEnv* env = nullptr;
    if (!vm_ || vm_->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_8) != JNI_OK)
        return nullptr;
    return env;
}
void ClientAccess::ResetMouse(JNIEnv* env, jobject client, SharedState& state) {
    if (!mouse_ || !ignore_ || !deltaX_ || !deltaY_)
        return;
    jobject mouse = env->GetObjectField(client, mouse_);
    if (mouse) {
        env->SetDoubleField(mouse, deltaX_, 0);
        env->SetDoubleField(mouse, deltaY_, 0);
        env->CallVoidMethod(mouse, ignore_);
        env->DeleteLocalRef(mouse);
        InterlockedIncrement(&state.mouseResets);
    }
}
void ClientAccess::ResetMouse(SharedState& state) {
    resetFrames_ = 2;
    JNIEnv* env = Environment();
    if (!env || !minecraft_ || !instance_)
        return;
    jobject client = env->CallStaticObjectMethod(minecraft_, instance_);
    if (client)
        ResetMouse(env, client, state);
    env->DeleteLocalRef(client);
    if (env->ExceptionCheck())
        env->ExceptionClear();
}
void ClientAccess::Frame(SharedState& state) {
    JNIEnv* env = Environment();
    if (!env || !minecraft_ || !instance_ || env->PushLocalFrame(8) != JNI_OK)
        return;
    jobject client = env->CallStaticObjectMethod(minecraft_, instance_);
    if (client && !env->ExceptionCheck()) {
        if (gui_ && screen_) {
            jobject gui = env->GetObjectField(client, gui_);
            jobject screen = gui ? env->CallObjectMethod(gui, screen_) : nullptr;
            Write(state.screenOpen, screen ? 1 : 0);
        }
        noDelay_.Apply(env, client, state);
        bridge_.Update(env, state);
        if (Read(state.visible) || resetFrames_ > 0) {
            ResetMouse(env, client, state);
            if (resetFrames_ > 0)
                --resetFrames_;
        }
        jobject player = env->GetObjectField(client, player_);
        aim_.Frame(env, client, player, state);
        if (player) {
            if (!yaw_) {
                jclass type = env->GetObjectClass(player);
                yaw_ = env->GetMethodID(type, "getYRot", "()F");
                pitch_ = env->GetMethodID(type, "getXRot", "()F");
            }
            if (yaw_ && pitch_ && !env->ExceptionCheck()) {
                Write(state.viewYaw, LONG(std::lround(env->CallFloatMethod(player, yaw_) * 1000)));
                Write(state.viewPitch,
                      LONG(std::lround(env->CallFloatMethod(player, pitch_) * 1000)));
            }
        }
    }
    if (env->ExceptionCheck())
        env->ExceptionClear();
    env->PopLocalFrame(nullptr);
}
void ClientAccess::Release(JNIEnv* env) {
    aim_.Release(env);
    bridge_.Release(env);
    if (env && minecraft_)
        env->DeleteGlobalRef(minecraft_);
    minecraft_ = nullptr;
    vm_ = nullptr;
}
void ClientAccess::DrawAim(SharedState& state, ImVec2 frame) {
    aim_.Draw(state, frame);
}
void ClientAccess::MouseMessage(UINT message, LPARAM value) {
    aim_.MouseMessage(message, value);
}
void ClientAccess::RestoreCooldown() {
    JNIEnv* env = Environment();
    if (!env || !minecraft_ || !instance_)
        return;
    bridge_.StopCombat(env);
    jobject client = env->CallStaticObjectMethod(minecraft_, instance_);
    if (client)
        noDelay_.Restore(env, client);
    env->DeleteLocalRef(client);
    if (env->ExceptionCheck())
        env->ExceptionClear();
}
}
