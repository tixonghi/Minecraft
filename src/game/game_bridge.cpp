#include "game_bridge.hpp"
#include "resources.hpp"
#include "settings.hpp"
#include "module_settings.hpp"
#include <algorithm>
#include <map>
#include <stdexcept>
#include <string_view>

namespace leon {
namespace {
using Bytes = std::vector<unsigned char>;
struct Constant {
    unsigned tag = 0, first = 0, second = 0;
    std::string text;
};
unsigned U2(const Bytes& bytes, size_t offset) {
    return (unsigned(bytes.at(offset)) << 8) | bytes.at(offset + 1);
}
unsigned U4(const Bytes& bytes, size_t offset) {
    return (U2(bytes, offset) << 16) | U2(bytes, offset + 2);
}
void Put2(Bytes& bytes, unsigned value) {
    bytes.push_back(static_cast<unsigned char>(value >> 8));
    bytes.push_back(static_cast<unsigned char>(value));
}
void Set2(Bytes& bytes, size_t offset, unsigned value) {
    bytes.at(offset) = static_cast<unsigned char>(value >> 8);
    bytes.at(offset + 1) = static_cast<unsigned char>(value);
}
struct ClassFile {
    Bytes bytes, extra;
    std::vector<Constant> constants;
    std::vector<size_t> offsets;
    std::string bridgeName = "cc/leonware/internal/Bridge";
    size_t poolEnd = 0;
    explicit ClassFile(const unsigned char* data, size_t length) : bytes(data, data + length) {
        if (U4(bytes, 0) != 0xCAFEBABE)
            throw std::runtime_error("Invalid class");
        constants.resize(U2(bytes, 8));
        offsets.resize(constants.size());
        size_t offset = 10;
        for (unsigned index = 1; index < constants.size(); ++index) {
            auto& item = constants[index];
            offsets[index] = offset;
            item.tag = bytes.at(offset++);
            switch (item.tag) {
            case 1: {
                unsigned textLength = U2(bytes, offset);
                offset += 2;
                item.text.assign(reinterpret_cast<const char*>(bytes.data() + offset), textLength);
                offset += textLength;
                break;
            }
            case 7:
            case 8:
            case 16:
            case 19:
            case 20:
                item.first = U2(bytes, offset);
                offset += 2;
                break;
            case 9:
            case 10:
            case 11:
            case 12:
            case 17:
            case 18:
                item.first = U2(bytes, offset);
                item.second = U2(bytes, offset + 2);
                offset += 4;
                break;
            case 3:
            case 4:
                offset += 4;
                break;
            case 5:
            case 6:
                offset += 8;
                ++index;
                break;
            case 15:
                offset += 3;
                break;
            default:
                throw std::runtime_error("Invalid constant");
            }
        }
        poolEnd = offset;
    }
    unsigned Add(unsigned tag, unsigned first, unsigned second = 0) {
        unsigned index = unsigned(constants.size());
        constants.push_back({tag, first, second, {}});
        extra.push_back(static_cast<unsigned char>(tag));
        Put2(extra, first);
        if (tag == 10 || tag == 12)
            Put2(extra, second);
        return index;
    }
    unsigned Text(std::string_view text) {
        unsigned index = unsigned(constants.size());
        constants.push_back({1, 0, 0, std::string(text)});
        extra.push_back(1);
        Put2(extra, unsigned(text.size()));
        extra.insert(extra.end(), text.begin(), text.end());
        return index;
    }
    unsigned Method(const char* name, const char* descriptor) {
        unsigned ownerName = Text(bridgeName);
        unsigned owner = Add(7, ownerName);
        unsigned methodName = Text(name), signature = Text(descriptor);
        unsigned pair = Add(12, methodName, signature);
        return Add(10, owner, pair);
    }
    std::string Owner(unsigned index) const {
        return constants.at(constants.at(constants.at(index).first).first).text;
    }
    std::string Name(unsigned index) const {
        return constants.at(constants.at(constants.at(index).second).first).text;
    }
    std::string Signature(unsigned index) const {
        return constants.at(constants.at(constants.at(index).second).second).text;
    }
    size_t Instruction(size_t offset, size_t start) const {
        unsigned code = bytes.at(offset);
        if (code == 170 || code == 171) {
            size_t table = offset + 1;
            while ((table - start) % 4)
                ++table;
            if (code == 170)
                return table + 12 + size_t(U4(bytes, table + 8) - U4(bytes, table + 4) + 1) * 4;
            return table + 8 + size_t(U4(bytes, table + 4)) * 8;
        }
        if (code == 196)
            return offset + (bytes.at(offset + 1) == 132 ? 6 : 4);
        if (code == 185 || code == 186 || code == 200 || code == 201)
            return offset + 5;
        if (code == 197)
            return offset + 4;
        if (code == 17 || code == 19 || code == 20 || code == 132 || (code >= 153 && code <= 168) ||
            (code >= 178 && code <= 184) || code == 187 || code == 189 || code == 192 ||
            code == 193 || code == 198 || code == 199)
            return offset + 3;
        if (code == 16 || code == 18 || (code >= 21 && code <= 25) || (code >= 54 && code <= 58) ||
            code == 169 || code == 188)
            return offset + 2;
        return offset + 1;
    }
    unsigned Patch(std::string_view className) {
        std::map<unsigned, unsigned> calls, fields, sprintReads;
        unsigned count = unsigned(constants.size());
        for (unsigned index = 1; index < count; ++index) {
            auto tag = constants[index].tag;
            if (tag != 9 && tag != 10)
                continue;
            std::string owner = Owner(index), name = Name(index), signature = Signature(index);
            if (className.ends_with("MultiPlayerGameMode") && tag == 10 &&
                owner == "net/minecraft/client/multiplayer/ClientPacketListener" && name == "send")
                calls[index] =
                    Method("sendGamePacket",
                           "(Ljava/lang/Object;Lnet/minecraft/network/protocol/Packet;)V");
            if (className.ends_with("LocalPlayer") && tag == 10 && name == "isSprinting" &&
                signature == "()Z")
                sprintReads[index] = Method("movementSprinting", "(Ljava/lang/Object;)Z");
            if (className.ends_with("LocalPlayer") && tag == 10 &&
                owner == "net/minecraft/world/item/component/UseEffects" &&
                name == "speedMultiplier" && signature == "()F")
                calls[index] = Method("multiplier", "(Ljava/lang/Object;)F");
            if (className.ends_with("LocalPlayer") && tag == 10 &&
                owner == "net/minecraft/client/player/ClientInput" && name == "tick" &&
                signature == "()V")
                calls[index] = Method("inputTick", "(Ljava/lang/Object;)V");
            if (className.ends_with("LocalPlayer") && tag == 10 &&
                name == "handlePortalTransitionEffect" && signature == "(Z)V")
                calls[index] = Method("portalEffect", "(Ljava/lang/Object;Z)V");
            if (className.ends_with("MouseHandler") && tag == 10 && name == "turn" &&
                signature == "(DD)V")
                calls[index] = Method("turnPlayer", "(Ljava/lang/Object;DD)V");
            if ((className.ends_with("Camera") || className.ends_with("GameRenderer")) &&
                tag == 10 && owner == "net/minecraft/client/renderer/Projection" &&
                name == "setupPerspective")
                calls[index] =
                    Method(className.ends_with("Camera") ? "worldPerspective" : "handPerspective",
                           "(Ljava/lang/Object;FFFFF)V");
            if (className.ends_with("Camera") && tag == 10 && owner == "org/joml/Matrix4f" &&
                name == "perspective" && signature == "(FFFFZ)Lorg/joml/Matrix4f;")
                calls[index] =
                    Method("cullingPerspective", "(Ljava/lang/Object;FFFFZ)Lorg/joml/Matrix4f;");
            if (className.ends_with("ClientLevel") && tag == 10 &&
                owner == "net/minecraft/world/entity/Entity" && signature == "()V" &&
                (name == "tick" || name == "rideTick"))
                calls[index] = Method(name.c_str(), "(Ljava/lang/Object;)V");
            if (className == "net/minecraft/client/Minecraft" && tag == 10) {
                if (name == "raycastHitResult" &&
                    owner == "net/minecraft/client/player/LocalPlayer")
                    calls[index] =
                        Method("raycastHitResult", "(Ljava/lang/Object;FLjava/lang/Object;)Lnet/"
                                                   "minecraft/world/phys/HitResult;");
                if (owner == "net/minecraft/client/multiplayer/MultiPlayerGameMode") {
                    if (name == "attack")
                        calls[index] = Method(
                            "attack", "(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;)V");
                    if (name == "useItemOn")
                        calls[index] = Method(
                            "useItemOn", "(Ljava/lang/Object;Ljava/lang/Object;Lnet/minecraft/"
                                         "world/InteractionHand;Lnet/minecraft/world/phys/"
                                         "BlockHitResult;)Lnet/minecraft/world/InteractionResult;");
                    if (name == "interact")
                        calls[index] =
                            Method("interact",
                                   "(Ljava/lang/Object;Ljava/lang/Object;Ljava/lang/Object;Lnet/"
                                   "minecraft/world/phys/EntityHitResult;Lnet/minecraft/world/"
                                   "InteractionHand;)Lnet/minecraft/world/InteractionResult;");
                }
            }
            if (className.ends_with("EntityRenderer") && tag == 9 &&
                owner == "net/minecraft/client/renderer/entity/state/EntityRenderState" &&
                (name == "nameTag" || name == "scoreText"))
                fields[index] = Method(name == "nameTag" ? "setName" : "setScore",
                                       "(Ljava/lang/Object;Ljava/lang/Object;)V");
        }
        std::map<unsigned, unsigned> reads;
        if (className == "net/minecraft/world/entity/Entity")
            for (unsigned index = 1; index < count; ++index)
                if (constants[index].tag == 9 &&
                    Owner(index) == "net/minecraft/world/entity/Entity" && Name(index) == "bb")
                    reads[index] =
                        Method("bounds", "(Ljava/lang/Object;)Lnet/minecraft/world/phys/AABB;");
        size_t offset = poolEnd + 6;
        unsigned interfaces = U2(bytes, offset);
        offset += 2 + interfaces * 2;
        auto attributes = [&](size_t& cursor, bool code, const std::string& method,
                              unsigned& changed) {
            unsigned count = U2(bytes, cursor);
            cursor += 2;
            for (unsigned index = 0; index < count; ++index) {
                unsigned name = U2(bytes, cursor), length = U4(bytes, cursor + 2);
                size_t data = cursor + 6;
                if (code && constants.at(name).text == "Code") {
                    size_t start = data + 8, end = start + U4(bytes, data + 4);
                    for (size_t instruction = start; instruction < end;) {
                        size_t next = Instruction(instruction, start);
                        unsigned operation = bytes.at(instruction);
                        if (operation == 182 && method == "aiStep") {
                            auto match = sprintReads.find(U2(bytes, instruction + 1));
                            if (match != sprintReads.end()) {
                                bytes[instruction] = 184;
                                Set2(bytes, instruction + 1, match->second);
                                ++changed;
                                instruction = next;
                                continue;
                            }
                        }
                        if (operation == 182 || operation == 181) {
                            auto& replacements = operation == 182 ? calls : fields;
                            auto match = replacements.find(U2(bytes, instruction + 1));
                            if (match != replacements.end()) {
                                bytes[instruction] = 184;
                                Set2(bytes, instruction + 1, match->second);
                                ++changed;
                            }
                        }
                        if (operation == 180 && method == "getBoundingBox") {
                            auto match = reads.find(U2(bytes, instruction + 1));
                            if (match != reads.end()) {
                                bytes[instruction] = 184;
                                Set2(bytes, instruction + 1, match->second);
                                ++changed;
                            }
                        }
                        instruction = next;
                    }
                }
                cursor = data + length;
            }
        };
        unsigned changed = 0;
        for (int section = 0; section < 2; ++section) {
            unsigned members = U2(bytes, offset);
            offset += 2;
            for (unsigned index = 0; index < members; ++index) {
                std::string method = constants.at(U2(bytes, offset + 2)).text;
                offset += 6;
                attributes(offset, section == 1, method, changed);
            }
        }
        return changed;
    }
    Bytes Finish() {
        Bytes result(bytes.begin(), bytes.begin() + poolEnd);
        Set2(result, 8, unsigned(constants.size()));
        result.insert(result.end(), extra.begin(), extra.end());
        result.insert(result.end(), bytes.begin() + poolEnd, bytes.end());
        return result;
    }
    void Rename(std::string_view name) {
        unsigned self = U2(bytes, poolEnd + 2);
        unsigned text = Text(name);
        Set2(bytes, offsets.at(self) + 1, text);
    }
    Bytes RenamePackage(std::string_view from, std::string_view to) const {
        Bytes result(bytes.begin(), bytes.begin() + 10);
        for (unsigned index = 1; index < constants.size(); ++index) {
            if (!offsets[index])
                continue;
            size_t end = poolEnd;
            for (unsigned next = index + 1; next < offsets.size(); ++next)
                if (offsets[next]) {
                    end = offsets[next];
                    break;
                }
            if (constants[index].tag != 1) {
                result.insert(result.end(), bytes.begin() + offsets[index], bytes.begin() + end);
                continue;
            }
            std::string text = constants[index].text;
            size_t position = 0;
            while ((position = text.find(from, position)) != std::string::npos) {
                text.replace(position, from.size(), to);
                position += to.size();
            }
            result.push_back(1);
            Put2(result, unsigned(text.size()));
            result.insert(result.end(), text.begin(), text.end());
        }
        result.insert(result.end(), bytes.begin() + poolEnd, bytes.end());
        return result;
    }
};
}

std::atomic<GameBridge*> GameBridge::active_{nullptr};
void JNICALL GameBridge::NativeTick(JNIEnv* env, jclass, jobject player, jint phase) {
    if (auto* self = active_.load(std::memory_order_acquire)) {
        self->scene_.Tick(env, player, phase);
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
            Write(self->state_->nativeFeatureError, 20);
            Write(self->state_->features.inventoryMove, 0);
            Write(self->state_->features.ghostHand, 0);
            Write(self->state_->features.freeCam, 0);
            self->scene_.Cancel(env, false);
            if (env->ExceptionCheck())
                env->ExceptionClear();
            return;
        }
        self->features_.Tick(env, player, phase);
        self->trigger_.Tick(env, player, phase, *self->state_);
    }
}
jint JNICALL GameBridge::NativeFeature(JNIEnv* env, jclass, jobject value, jobject extra,
                                       jint kind) {
    auto* self = active_.load(std::memory_order_acquire);
    if (!self)
        return 0;
    int result = self->scene_.Event(env, value, kind);
    if (!env->ExceptionCheck() && result == SceneFeatures::Unhandled)
        result = self->features_.Event(env, value, extra, kind);
    else if (!env->ExceptionCheck() && kind == 6 && result == 1)
        self->features_.Event(env, value, extra, kind);
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        Write(self->state_->nativeFeatureError, kind + 1);
        return 0;
    }
    return result;
}
void GameBridge::StopCombat(JNIEnv* env) {
    if (bridge_ && nativeEvents_)
        env->CallStaticVoidMethod(bridge_, nativeEvents_, JNI_FALSE);
    trigger_.Cancel(env);
    scene_.Cancel(env, false);
    features_.Cancel(env, true);
}
void JNICALL GameBridge::Transform(jvmtiEnv* tooling, JNIEnv*, jclass, jobject, const char* name,
                                   jobject, jint length, const unsigned char* bytes,
                                   jint* newLength, unsigned char** newBytes) {
    GameBridge* self = nullptr;
    tooling->GetEnvironmentLocalStorage(reinterpret_cast<void**>(&self));
    if (!self || !self->transforming_ || !name)
        return;
    std::string_view target(name);
    if (target != "net/minecraft/client/player/LocalPlayer" &&
        target != "net/minecraft/client/multiplayer/ClientLevel" &&
        target != "net/minecraft/client/renderer/entity/EntityRenderer" &&
        target != "net/minecraft/world/entity/Entity" &&
        target != "net/minecraft/client/Minecraft" &&
        target != "net/minecraft/client/MouseHandler" && target != "net/minecraft/client/Camera" &&
        target != "net/minecraft/client/renderer/GameRenderer" &&
        target != "net/minecraft/client/multiplayer/MultiPlayerGameMode")
        return;
    try {
        ClassFile file(bytes, length);
        file.bridgeName = self->bridgeName_;
        if (!file.Patch(target))
            return;
        Bytes result = file.Finish();
        unsigned char* memory = nullptr;
        if (tooling->Allocate(jlong(result.size()), &memory) == JVMTI_ERROR_NONE) {
            memcpy(memory, result.data(), result.size());
            *newLength = jint(result.size());
            *newBytes = memory;
            ++self->transformed_;
        }
    } catch (const std::exception&) {
        Log(L"Could not transform a Minecraft class.");
    }
}
bool GameBridge::Prepare(JNIEnv* env, jclass minecraft, HMODULE module, SharedState& state) {
    state_ = &state;
    JavaVM* vm = nullptr;
    env->GetJavaVM(&vm);
    if (vm->GetEnv(reinterpret_cast<void**>(&tooling_), JVMTI_VERSION_1_2) != JNI_OK)
        return false;
    jvmtiCapabilities capability{};
    capability.can_retransform_classes = 1;
    jvmtiError status = tooling_->AddCapabilities(&capability);
    Write(state.bridgeError, status);
    if (status != JVMTI_ERROR_NONE)
        return false;
    if (env->PushLocalFrame(32) != JNI_OK)
        return false;
    jclass classType = env->FindClass("java/lang/Class");
    auto loaderMethod = env->GetMethodID(classType, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject loader = env->CallObjectMethod(minecraft, loaderMethod);
    jclass loaderType = env->FindClass("java/lang/ClassLoader");
    auto load = env->GetMethodID(loaderType, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;");
    auto loadClass = [&](const char* name) {
        jstring text = env->NewStringUTF(name);
        return static_cast<jclass>(env->CallObjectMethod(loader, load, text));
    };
    auto bytes = ResourceBytes(module, kBridgeResource);
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char value : bytes)
        hash = (hash ^ value) * 1099511628211ull;
    std::string package = "cc/leonware/internal/v" + std::to_string(hash) + "/";
    bridgeName_ = package + "Bridge";
    std::string dottedName = bridgeName_;
    std::replace(dottedName.begin(), dottedName.end(), '/', '.');
    jclass bridge = loadClass(dottedName.c_str());
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        size_t offset = 0;
        auto integer = [&]() {
            uint32_t result = 0;
            if (offset + 4 > bytes.size())
                throw std::runtime_error("Invalid JVM bundle");
            memcpy(&result, bytes.data() + offset, 4);
            offset += 4;
            return result;
        };
        try {
            unsigned count = integer();
            for (unsigned index = 0; index < count; ++index) {
                unsigned nameSize = integer(), classSize = integer();
                if (offset + nameSize + classSize > bytes.size())
                    throw std::runtime_error("Invalid JVM class");
                std::string name(reinterpret_cast<const char*>(bytes.data() + offset), nameSize);
                offset += nameSize;
                ClassFile file(bytes.data() + offset, classSize);
                offset += classSize;
                auto renamed = file.RenamePackage("cc/leonware/internal/", package);
                name.replace(0, sizeof("cc/leonware/internal/") - 1, package);
                jclass defined = env->DefineClass(name.c_str(), loader,
                                                  reinterpret_cast<const jbyte*>(renamed.data()),
                                                  jsize(renamed.size()));
                if (env->ExceptionCheck())
                    break;
                if (name == bridgeName_)
                    bridge = defined;
                else
                    env->DeleteLocalRef(defined);
            }
        } catch (const std::exception&) {
            Write(state.bridgeError, -3);
        }
    }
    if (bridge && !env->ExceptionCheck()) {
        bridge_ = static_cast<jclass>(env->NewGlobalRef(bridge));
        nativeEvents_ = env->GetStaticMethodID(bridge_, "setNativeEvents", "(Z)V");
        JNINativeMethod methods[]{{const_cast<char*>("nativeTick"),
                                   const_cast<char*>("(Ljava/lang/Object;I)V"),
                                   reinterpret_cast<void*>(NativeTick)},
                                  {const_cast<char*>("nativeFeature"),
                                   const_cast<char*>("(Ljava/lang/Object;Ljava/lang/Object;I)I"),
                                   reinterpret_cast<void*>(NativeFeature)}};
        natives_ = env->RegisterNatives(bridge_, methods, 2) == JNI_OK;
        bool triggerReady = natives_ && trigger_.Prepare(env, minecraft, bridge_) &&
                            features_.Prepare(env, bridge_, state) &&
                            scene_.Prepare(env, bridge_, state);
        Write(state.triggerReady, triggerReady ? 1 : -1);
        if (triggerReady) {
            active_.store(this, std::memory_order_release);
            env->CallStaticVoidMethod(bridge_, nativeEvents_, JNI_TRUE);
        }
        const char* names[]{"noSlow", "boat", "nameTags", "boatMode", "horizontal", "vertical"};
        const char* signatures[]{"Z", "Z", "Z", "I", "F", "F"};
        for (unsigned index = 0; index < 6; ++index)
            fields_[index] = env->GetStaticFieldID(bridge_, names[index], signatures[index]);
        const char* metrics[]{"noSlowTicks", "noSlowOverrides", "boatBoosts"};
        for (unsigned index = 0; index < 3; ++index)
            metrics_[index] = env->GetStaticFieldID(bridge_, metrics[index], "I");
        describe_ =
            env->GetStaticMethodID(bridge_, "describe", "(Ljava/lang/Object;)[Ljava/lang/String;");
        reset_ = env->GetStaticMethodID(bridge_, "reset", "()V");
        droppedItems_ = env->GetStaticMethodID(bridge_, "droppedItems", "()[Ljava/lang/Object;");
        droppedName_ = env->GetStaticMethodID(bridge_, "droppedName",
                                              "(Ljava/lang/Object;)Ljava/lang/String;");
        auto optionsField = env->GetStaticFieldID(bridge_, "options", "[I");
        options_ = static_cast<jintArray>(
            env->NewGlobalRef(env->GetStaticObjectField(bridge_, optionsField)));
        auto itemsField = env->GetStaticFieldID(bridge_, "customItems", "[Ljava/lang/String;");
        items_ = static_cast<jobjectArray>(
            env->NewGlobalRef(env->GetStaticObjectField(bridge_, itemsField)));
        actionBits_ = env->GetStaticFieldID(bridge_, "actionBits", "I");
        actionPulses_ = env->GetStaticFieldID(bridge_, "actionPulses", "I");
        menuOpen_ = env->GetStaticFieldID(bridge_, "menuOpen", "Z");
        friends_ = env->GetStaticFieldID(bridge_, "friends", "Ljava/lang/String;");
        message_ = env->GetStaticFieldID(bridge_, "message", "Ljava/lang/String;");
        messageSequence_ = env->GetStaticFieldID(bridge_, "messageSequence", "I");
        seenMessage_ = env->GetStaticIntField(bridge_, messageSequence_);
        friendChanges_ = env->GetStaticFieldID(bridge_, "friendChanges", "I");
        swapActions_ = env->GetStaticFieldID(bridge_, "swapActions", "I");
        pearlThrows_ = env->GetStaticFieldID(bridge_, "pearlThrows", "I");
        poll_ = env->GetStaticMethodID(bridge_, "poll", "()V");
        configLoaded_ = env->GetStaticMethodID(bridge_, "configLoaded", "()V");
        slowed_ = env->GetStaticMethodID(bridge_, "swapsSlowed", "()Z");
        auto catalogMethod = env->GetStaticMethodID(bridge_, "catalog", "()[Ljava/lang/String;");
        auto catalog =
            static_cast<jobjectArray>(env->CallStaticObjectMethod(bridge_, catalogMethod));
        std::vector<std::pair<std::string, std::string>> entries;
        if (catalog && !env->ExceptionCheck())
            for (jsize index = 0; index < env->GetArrayLength(catalog); ++index) {
                auto value = static_cast<jstring>(env->GetObjectArrayElement(catalog, index));
                const char* text = env->GetStringUTFChars(value, nullptr);
                if (text) {
                    std::string entry(text);
                    size_t separator = entry.find('\t');
                    entries.emplace_back(
                        entry.substr(0, separator),
                        separator == std::string::npos ? entry : entry.substr(separator + 1));
                    env->ReleaseStringUTFChars(value, text);
                }
                env->DeleteLocalRef(value);
            }
        SetItemCatalog(std::move(entries));
        const char* targets[]{"net.minecraft.client.player.LocalPlayer",
                              "net.minecraft.client.multiplayer.ClientLevel",
                              "net.minecraft.client.renderer.entity.EntityRenderer",
                              "net.minecraft.world.entity.Entity",
                              "net.minecraft.client.Minecraft",
                              "net.minecraft.client.MouseHandler",
                              "net.minecraft.client.Camera",
                              "net.minecraft.client.renderer.GameRenderer",
                              "net.minecraft.client.multiplayer.MultiPlayerGameMode"};
        for (unsigned index = 0; index < targets_.size(); ++index) {
            jclass type = loadClass(targets[index]);
            if (type && !env->ExceptionCheck())
                targets_[index] = static_cast<jclass>(env->NewGlobalRef(type));
        }
        if (!env->ExceptionCheck() && std::all_of(targets_.begin(), targets_.end(),
                                                  [](jclass value) { return value != nullptr; })) {
            tooling_->SetEnvironmentLocalStorage(this);
            jvmtiEventCallbacks callbacks{};
            callbacks.ClassFileLoadHook = Transform;
            tooling_->SetEventCallbacks(&callbacks, sizeof(callbacks));
            tooling_->SetEventNotificationMode(JVMTI_ENABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK,
                                               nullptr);
            transforming_ = true;
            status = tooling_->RetransformClasses(jint(targets_.size()), targets_.data());
            Write(state.bridgeError, status);
            ready_ = status == JVMTI_ERROR_NONE && transformed_ == targets_.size();
        }
    }
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        Write(state.bridgeError, -1);
    }
    env->PopLocalFrame(nullptr);
    Write(state.bridgeReady, ready_ ? 1 : -1);
    if (!ready_) {
        if (bridge_ && nativeEvents_)
            env->CallStaticVoidMethod(bridge_, nativeEvents_, JNI_FALSE);
        Write(state.triggerReady, -1);
    }
    return ready_;
}
void GameBridge::Update(JNIEnv* env, SharedState& state) {
    if (!ready_)
        return;
    LONG configLoads = Read(state.configLoads);
    if (synchronized_ && configLoads != configLoads_)
        env->CallStaticVoidMethod(bridge_, configLoaded_);
    configLoads_ = configLoads;
    std::array<jint, 128> options{};
    for (const auto& field : FeatureFields)
        if (field.id < options.size())
            options[field.id] = Read(state.features.*field.member);
    if (!synchronized_ || options != sentOptions_) {
        env->SetIntArrayRegion(options_, 0, jsize(options.size()), options.data());
        sentOptions_ = options;
    }
    for (unsigned index = 0; index < 3; ++index) {
        std::string value(state.customItems[index]);
        if (!synchronized_ || value != sentItems_[index]) {
            jstring text = env->NewStringUTF(value.c_str());
            env->SetObjectArrayElement(items_, index, text);
            env->DeleteLocalRef(text);
            sentItems_[index] = value;
        }
    }
    std::string configured(state.friends);
    auto javaText = [&](jfieldID field) {
        auto value = static_cast<jstring>(env->GetStaticObjectField(bridge_, field));
        const char* chars = value ? env->GetStringUTFChars(value, nullptr) : nullptr;
        std::string result = chars ? chars : "";
        if (chars)
            env->ReleaseStringUTFChars(value, chars);
        if (value)
            env->DeleteLocalRef(value);
        return result;
    };
    jint friendRevision = env->GetStaticIntField(bridge_, friendChanges_);
    if (!synchronized_ || configured != sentFriends_) {
        jstring text = env->NewStringUTF(configured.c_str());
        env->SetStaticObjectField(bridge_, friends_, text);
        env->DeleteLocalRef(text);
        sentFriends_ = configured;
        seenFriends_ = friendRevision;
    } else if (seenFriends_ != friendRevision) {
        sentFriends_ = javaText(friends_);
        strncpy_s(state.friends, sentFriends_.c_str(), _TRUNCATE);
        seenFriends_ = friendRevision;
        Write(state.friendChanges, friendRevision);
    }
    DWORD foregroundProcess = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
    bool acceptsInput = foregroundProcess == GetCurrentProcessId() && !Read(state.visible);
    jint actionBits = 0;
    for (unsigned index = 0; index < 6; ++index) {
        LONG key = Read(ActionBinding(state, index));
        if (acceptsInput && key && (GetAsyncKeyState(key) & 0x8000))
            actionBits |= 1 << index;
    }
    env->SetStaticIntField(bridge_, actionBits_, actionBits);
    jint pulses = acceptsInput ? env->GetStaticIntField(bridge_, actionPulses_) : 0;
    env->SetStaticIntField(bridge_, actionPulses_, pulses | (actionBits & ~previousActionBits_));
    previousActionBits_ = actionBits;
    env->SetStaticBooleanField(bridge_, menuOpen_, Read(state.visible) != 0);
    env->CallStaticVoidMethod(bridge_, poll_);
    jint messageRevision = env->GetStaticIntField(bridge_, messageSequence_);
    if (messageRevision != seenMessage_) {
        Notify(state, javaText(message_));
        seenMessage_ = messageRevision;
    }
    Write(state.swapActions, env->GetStaticIntField(bridge_, swapActions_));
    Write(state.pearlThrows, env->GetStaticIntField(bridge_, pearlThrows_));
    Write(state.swapSlowed, env->CallStaticBooleanMethod(bridge_, slowed_) ? 1 : 0);
    synchronized_ = true;
    env->SetStaticBooleanField(bridge_, fields_[0], Read(state.noSlowEnabled) != 0);
    env->SetStaticBooleanField(bridge_, fields_[1], Read(state.boatEnabled) != 0);
    env->SetStaticBooleanField(bridge_, fields_[2],
                               Read(state.nameTagsEnabled) != 0 || Read(state.nameTagsDrawn) > 0);
    env->SetStaticIntField(bridge_, fields_[3], Read(state.boatMode));
    env->SetStaticFloatField(bridge_, fields_[4],
                             Read(state.boatHorizontal) ? Read(state.boatHorizontalSpeed) / 100.f
                                                        : 0.f);
    env->SetStaticFloatField(bridge_, fields_[5],
                             Read(state.boatVertical) ? Read(state.boatVerticalSpeed) / 100.f
                                                      : 0.f);
    Write(state.noSlowTicks, env->GetStaticIntField(bridge_, metrics_[0]));
    Write(state.noSlowOverrides, env->GetStaticIntField(bridge_, metrics_[1]));
    Write(state.boatBoosts, env->GetStaticIntField(bridge_, metrics_[2]));
}
jobjectArray GameBridge::Describe(JNIEnv* env, jobject player) const {
    return ready_
               ? static_cast<jobjectArray>(env->CallStaticObjectMethod(bridge_, describe_, player))
               : nullptr;
}
jobjectArray GameBridge::DroppedItems(JNIEnv* env) const {
    return ready_ ? static_cast<jobjectArray>(env->CallStaticObjectMethod(bridge_, droppedItems_))
                  : nullptr;
}
void* GameBridge::VulkanPresent(JNIEnv* env) const {
    if (!bridge_ || !env)
        return nullptr;
    auto method = env->GetStaticMethodID(bridge_, "vulkanPresentAddress", "()J");
    auto address = method ? env->CallStaticLongMethod(bridge_, method) : 0;
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        return nullptr;
    }
    return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
}
jstring GameBridge::DroppedName(JNIEnv* env, jobject item) const {
    return ready_ ? static_cast<jstring>(env->CallStaticObjectMethod(bridge_, droppedName_, item))
                  : nullptr;
}
void GameBridge::Release(JNIEnv* env) {
    if (env) {
        StopCombat(env);
        if (bridge_ && natives_)
            env->UnregisterNatives(bridge_);
        active_.store(nullptr, std::memory_order_release);
    }
    if (env && bridge_ && reset_)
        env->CallStaticVoidMethod(bridge_, reset_);
    transforming_ = false;
    if (tooling_) {
        if (transformed_ && std::all_of(targets_.begin(), targets_.end(),
                                        [](jclass value) { return value != nullptr; })) {
            jvmtiError result =
                tooling_->RetransformClasses(jint(targets_.size()), targets_.data());
            if (result != JVMTI_ERROR_NONE)
                Log(L"Minecraft class restoration failed: " + std::to_wstring(result));
        }
        tooling_->SetEventNotificationMode(JVMTI_DISABLE, JVMTI_EVENT_CLASS_FILE_LOAD_HOOK,
                                           nullptr);
        tooling_->DisposeEnvironment();
    }
    if (env) {
        trigger_.Release(env);
        scene_.Release(env);
        features_.Release(env);
        if (options_)
            env->DeleteGlobalRef(options_);
        if (items_)
            env->DeleteGlobalRef(items_);
        for (auto type : targets_)
            if (type)
                env->DeleteGlobalRef(type);
        if (bridge_)
            env->DeleteGlobalRef(bridge_);
        if (env->ExceptionCheck())
            env->ExceptionClear();
    }
    targets_ = {};
    bridge_ = nullptr;
    tooling_ = nullptr;
    ready_ = false;
    natives_ = false;
    state_ = nullptr;
}
}
