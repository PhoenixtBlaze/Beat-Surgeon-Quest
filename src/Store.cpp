// Android Keystore AES-GCM, as proposed for the Quest port. No plaintext fallback.

#include "Store.hpp"

#include <dlfcn.h>
#include <fcntl.h>
#include <jni.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "main.hpp"

namespace Surgeon::Store {
    namespace {
        constexpr char const* File = "/data/data/com.beatgames.beatsaber/files/beat-surgeon-login.bin";
        constexpr char const* Plain = "/data/data/com.beatgames.beatsaber/files/beat-surgeon-login.json";
        constexpr char const* Alias = "beat_surgeon_login";
        constexpr uint8_t Version = 1;
        constexpr int IvSize = 12, TagBits = 128;

        void Wipe(std::string& text) {
            volatile char* bytes = text.empty() ? nullptr : text.data();
            for (size_t i = 0; bytes && i < text.size(); i++)
                bytes[i] = 0;
            text.clear();
        }

        JavaVM* Vm() {
            static JavaVM* vm = []() -> JavaVM* {
                JavaVM* found = nullptr;
                jsize count = 0;
                auto get = (jint(*)(JavaVM**, jsize, jsize*)) dlsym(RTLD_DEFAULT, "JNI_GetCreatedJavaVMs");
                if (!get) {
                    if (void* art = dlopen("libart.so", RTLD_NOW))
                        get = (jint(*)(JavaVM**, jsize, jsize*)) dlsym(art, "JNI_GetCreatedJavaVMs");
                }
                if (get)
                    get(&found, 1, &count);
                return count > 0 ? found : nullptr;
            }();
            return vm;
        }

        JNIEnv* Env() {
            auto vm = Vm();
            if (!vm)
                return nullptr;
            JNIEnv* env = nullptr;
            if (vm->GetEnv((void**) &env, JNI_VERSION_1_6) == JNI_OK)
                return env;
            return vm->AttachCurrentThread(&env, nullptr) == JNI_OK ? env : nullptr;
        }

        bool Ok(JNIEnv* env) {
            if (!env->ExceptionCheck())
                return true;
            env->ExceptionClear();
            return false;
        }

        struct Frame {
            JNIEnv* env;
            bool ok;
            Frame(JNIEnv* env, jint size = 64) : env(env), ok(env && env->PushLocalFrame(size) == 0) {}
            ~Frame() {
                if (ok)
                    env->PopLocalFrame(nullptr);
            }
        };

        jobject Key(JNIEnv* env, bool create) {
            jclass storeClass = env->FindClass("java/security/KeyStore");
            jmethodID getInstance = env->GetStaticMethodID(storeClass, "getInstance", "(Ljava/lang/String;)Ljava/security/KeyStore;");
            jobject store = env->CallStaticObjectMethod(storeClass, getInstance, env->NewStringUTF("AndroidKeyStore"));
            if (!Ok(env) || !store)
                return nullptr;
            env->CallVoidMethod(store, env->GetMethodID(storeClass, "load", "(Ljava/security/KeyStore$LoadStoreParameter;)V"), nullptr);
            if (!Ok(env))
                return nullptr;
            jstring alias = env->NewStringUTF(Alias);
            jboolean have = env->CallBooleanMethod(store, env->GetMethodID(storeClass, "containsAlias", "(Ljava/lang/String;)Z"), alias);
            if (!Ok(env))
                return nullptr;
            if (!have) {
                if (!create)
                    return nullptr;
                jclass genClass = env->FindClass("javax/crypto/KeyGenerator");
                jobject gen = env->CallStaticObjectMethod(genClass, env->GetStaticMethodID(genClass, "getInstance", "(Ljava/lang/String;Ljava/lang/String;)Ljavax/crypto/KeyGenerator;"), env->NewStringUTF("AES"), env->NewStringUTF("AndroidKeyStore"));
                if (!Ok(env) || !gen)
                    return nullptr;
                jclass specClass = env->FindClass("android/security/keystore/KeyGenParameterSpec$Builder");
                jobject builder = env->NewObject(specClass, env->GetMethodID(specClass, "<init>", "(Ljava/lang/String;I)V"), alias, 3); // encrypt | decrypt
                jclass stringClass = env->FindClass("java/lang/String");
                jobjectArray modes = env->NewObjectArray(1, stringClass, env->NewStringUTF("GCM"));
                jobjectArray pads = env->NewObjectArray(1, stringClass, env->NewStringUTF("NoPadding"));
                builder = env->CallObjectMethod(builder, env->GetMethodID(specClass, "setBlockModes", "([Ljava/lang/String;)Landroid/security/keystore/KeyGenParameterSpec$Builder;"), modes);
                builder = env->CallObjectMethod(builder, env->GetMethodID(specClass, "setEncryptionPaddings", "([Ljava/lang/String;)Landroid/security/keystore/KeyGenParameterSpec$Builder;"), pads);
                builder = env->CallObjectMethod(builder, env->GetMethodID(specClass, "setKeySize", "(I)Landroid/security/keystore/KeyGenParameterSpec$Builder;"), 256);
                jobject spec = env->CallObjectMethod(builder, env->GetMethodID(specClass, "build", "()Landroid/security/keystore/KeyGenParameterSpec;"));
                env->CallVoidMethod(gen, env->GetMethodID(genClass, "init", "(Ljava/security/spec/AlgorithmParameterSpec;)V"), spec);
                env->CallObjectMethod(gen, env->GetMethodID(genClass, "generateKey", "()Ljavax/crypto/SecretKey;"));
                if (!Ok(env))
                    return nullptr;
            }
            jobject key = env->CallObjectMethod(store, env->GetMethodID(storeClass, "getKey", "(Ljava/lang/String;[C)Ljava/security/Key;"), alias, nullptr);
            return Ok(env) ? key : nullptr;
        }

        bool Crypt(JNIEnv* env, bool encrypt, std::string const& iv, std::string const& input, std::string& output) {
            jobject key = Key(env, encrypt);
            if (!key)
                return false;
            jclass cipherClass = env->FindClass("javax/crypto/Cipher");
            jobject cipher = env->CallStaticObjectMethod(cipherClass, env->GetStaticMethodID(cipherClass, "getInstance", "(Ljava/lang/String;)Ljavax/crypto/Cipher;"), env->NewStringUTF("AES/GCM/NoPadding"));
            if (!Ok(env) || !cipher)
                return false;
            jclass gcmClass = env->FindClass("javax/crypto/spec/GCMParameterSpec");
            jbyteArray ivBytes = env->NewByteArray(IvSize);
            env->SetByteArrayRegion(ivBytes, 0, IvSize, (jbyte const*) iv.data());
            jobject gcm = env->NewObject(gcmClass, env->GetMethodID(gcmClass, "<init>", "(I[B)V"), TagBits, ivBytes);
            env->CallVoidMethod(cipher, env->GetMethodID(cipherClass, "init", "(ILjava/security/Key;Ljava/security/spec/AlgorithmParameterSpec;)V"), encrypt ? 1 : 2, key, gcm);
            if (!Ok(env))
                return false;
            jbyteArray inBytes = env->NewByteArray((jsize) input.size());
            if (!input.empty())
                env->SetByteArrayRegion(inBytes, 0, (jsize) input.size(), (jbyte const*) input.data());
            auto outBytes = (jbyteArray) env->CallObjectMethod(cipher, env->GetMethodID(cipherClass, "doFinal", "([B)[B"), inBytes);
            if (!Ok(env) || !outBytes)
                return false;
            jsize size = env->GetArrayLength(outBytes);
            output.assign((size_t) size, '\0');
            env->GetByteArrayRegion(outBytes, 0, size, (jbyte*) output.data());
            return Ok(env);
        }

        std::string FreshIv(JNIEnv* env) {
            jclass randomClass = env->FindClass("java/security/SecureRandom");
            jobject random = env->NewObject(randomClass, env->GetMethodID(randomClass, "<init>", "()V"));
            jbyteArray bytes = env->NewByteArray(IvSize);
            env->CallVoidMethod(random, env->GetMethodID(randomClass, "nextBytes", "([B)V"), bytes);
            if (!Ok(env))
                return "";
            std::string iv(IvSize, '\0');
            env->GetByteArrayRegion(bytes, 0, IvSize, (jbyte*) iv.data());
            return iv;
        }

        bool Write(char const* path, std::string const& blob) {
            int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (fd < 0)
                return false;
            fchmod(fd, 0600);
            ssize_t wrote = write(fd, blob.data(), blob.size());
            close(fd);
            return wrote == (ssize_t) blob.size();
        }

        std::string Named(std::string const& name) {
            if (name.empty() || name.size() > 16)
                return "";
            for (char c : name)
                if (c < 'a' || c > 'z')
                    return "";
            return std::string("/data/data/com.beatgames.beatsaber/files/beat-surgeon-") + name + ".bin";
        }

        std::string ReadFile(char const* path) {
            int fd = open(path, O_RDONLY);
            if (fd < 0)
                return "";
            std::string text;
            char part[512];
            for (ssize_t got; (got = read(fd, part, sizeof part)) > 0;)
                text.append(part, (size_t) got);
            close(fd);
            return text;
        }
    }

    std::string Load() {
        auto env = Env();
        if (!env) {
            logger.error("No Android runtime for the login key");
            return "";
        }
        Frame frame(env);
        if (!frame.ok)
            return "";
        std::string blob = ReadFile(File);
        if (blob.size() < 1 + IvSize + 16 || (uint8_t) blob[0] != Version) {
            // An old plaintext login is removed. It is never read back into use.
            if (!blob.empty() || !ReadFile(Plain).empty()) {
                unlink(File);
                unlink(Plain);
                logger.warn("The saved login could not be read. Sign in again");
            }
            return "";
        }
        std::string iv = blob.substr(1, IvSize), packed = blob.substr(1 + IvSize), plain;
        if (!Crypt(env, false, iv, packed, plain)) {
            Wipe(plain);
            unlink(File);
            unlink(Plain);
            logger.warn("The login key is gone. Sign in again");
            return "";
        }
        unlink(Plain);
        return plain;
    }

    bool Save(std::string const& text) {
        auto env = Env();
        if (!env || text.empty())
            return false;
        Frame frame(env);
        if (!frame.ok)
            return false;
        std::string iv = FreshIv(env), packed;
        if (iv.size() != IvSize || !Crypt(env, true, iv, text, packed) || packed.size() < 16)
            return false;
        std::string blob;
        blob.push_back((char) Version);
        blob += iv;
        blob += packed;
        bool ok = Write(File, blob);
        unlink(Plain);
        Wipe(packed);
        return ok;
    }

    void Clear() {
        unlink(File);
        unlink(Plain);
    }

    std::string LoadNamed(std::string const& name) {
        auto path = Named(name);
        auto env = Env();
        if (path.empty() || !env)
            return "";
        Frame frame(env);
        if (!frame.ok)
            return "";
        std::string blob = ReadFile(path.c_str());
        if (blob.size() < 1 + IvSize + 16 || (uint8_t) blob[0] != Version) {
            if (!blob.empty())
                unlink(path.c_str());
            return "";
        }
        std::string iv = blob.substr(1, IvSize), packed = blob.substr(1 + IvSize), plain;
        if (!Crypt(env, false, iv, packed, plain)) {
            Wipe(plain);
            unlink(path.c_str());
            return "";
        }
        return plain;
    }

    bool SaveNamed(std::string const& name, std::string const& text) {
        auto path = Named(name);
        auto env = Env();
        if (path.empty() || !env || text.empty())
            return false;
        Frame frame(env);
        if (!frame.ok)
            return false;
        std::string iv = FreshIv(env), packed;
        if (iv.size() != IvSize || !Crypt(env, true, iv, text, packed) || packed.size() < 16)
            return false;
        std::string blob;
        blob.push_back((char) Version);
        blob += iv;
        blob += packed;
        bool ok = Write(path.c_str(), blob);
        Wipe(packed);
        return ok;
    }

    void ClearNamed(std::string const& name) {
        auto path = Named(name);
        if (!path.empty())
            unlink(path.c_str());
    }
}
