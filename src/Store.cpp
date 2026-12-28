// Android Keystore AES-256-GCM with Keystore-generated IVs. No plaintext fallback.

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

        struct JniAttach {
            JavaVM* vm = nullptr;
            JNIEnv* env = nullptr;
            bool attached = false;

            JniAttach() : vm(Vm()) {
                if (!vm)
                    return;
                jint state = vm->GetEnv((void**) &env, JNI_VERSION_1_6);
                if (state == JNI_OK)
                    return;
                if (state == JNI_EDETACHED && vm->AttachCurrentThread(&env, nullptr) == JNI_OK) {
                    attached = true;
                    return;
                }
                env = nullptr;
            }
            ~JniAttach() {
                if (attached && vm)
                    vm->DetachCurrentThread();
            }
            JniAttach(JniAttach const&) = delete;
            JniAttach& operator=(JniAttach const&) = delete;
        };

        bool Ok(JNIEnv* env) {
            if (!env || !env->ExceptionCheck())
                return env != nullptr;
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
            if (!Ok(env) || !storeClass)
                return nullptr;
            jmethodID getInstance = env->GetStaticMethodID(storeClass, "getInstance", "(Ljava/lang/String;)Ljava/security/KeyStore;");
            if (!Ok(env) || !getInstance)
                return nullptr;
            jobject store = env->CallStaticObjectMethod(storeClass, getInstance, env->NewStringUTF("AndroidKeyStore"));
            if (!Ok(env) || !store)
                return nullptr;
            jmethodID loadId = env->GetMethodID(storeClass, "load", "(Ljava/security/KeyStore$LoadStoreParameter;)V");
            if (!Ok(env) || !loadId)
                return nullptr;
            env->CallVoidMethod(store, loadId, nullptr);
            if (!Ok(env))
                return nullptr;
            jstring alias = env->NewStringUTF(Alias);
            jmethodID containsId = env->GetMethodID(storeClass, "containsAlias", "(Ljava/lang/String;)Z");
            if (!Ok(env) || !containsId || !alias)
                return nullptr;
            jboolean have = env->CallBooleanMethod(store, containsId, alias);
            if (!Ok(env))
                return nullptr;
            if (!have) {
                if (!create)
                    return nullptr;
                jclass genClass = env->FindClass("javax/crypto/KeyGenerator");
                if (!Ok(env) || !genClass)
                    return nullptr;
                jmethodID genGet = env->GetStaticMethodID(genClass, "getInstance", "(Ljava/lang/String;Ljava/lang/String;)Ljavax/crypto/KeyGenerator;");
                if (!Ok(env) || !genGet)
                    return nullptr;
                jobject gen = env->CallStaticObjectMethod(genClass, genGet, env->NewStringUTF("AES"), env->NewStringUTF("AndroidKeyStore"));
                if (!Ok(env) || !gen)
                    return nullptr;
                jclass specClass = env->FindClass("android/security/keystore/KeyGenParameterSpec$Builder");
                jclass stringClass = env->FindClass("java/lang/String");
                if (!Ok(env) || !specClass || !stringClass)
                    return nullptr;
                jobject builder = env->NewObject(specClass, env->GetMethodID(specClass, "<init>", "(Ljava/lang/String;I)V"), alias, 3); // PURPOSE_ENCRYPT | PURPOSE_DECRYPT
                if (!Ok(env) || !builder)
                    return nullptr;
                jobjectArray modes = env->NewObjectArray(1, stringClass, env->NewStringUTF("GCM"));
                jobjectArray pads = env->NewObjectArray(1, stringClass, env->NewStringUTF("NoPadding"));
                if (!Ok(env) || !modes || !pads)
                    return nullptr;
                builder = env->CallObjectMethod(builder, env->GetMethodID(specClass, "setBlockModes", "([Ljava/lang/String;)Landroid/security/keystore/KeyGenParameterSpec$Builder;"), modes);
                if (!Ok(env) || !builder)
                    return nullptr;
                builder = env->CallObjectMethod(builder, env->GetMethodID(specClass, "setEncryptionPaddings", "([Ljava/lang/String;)Landroid/security/keystore/KeyGenParameterSpec$Builder;"), pads);
                if (!Ok(env) || !builder)
                    return nullptr;
                builder = env->CallObjectMethod(builder, env->GetMethodID(specClass, "setKeySize", "(I)Landroid/security/keystore/KeyGenParameterSpec$Builder;"), 256);
                if (!Ok(env) || !builder)
                    return nullptr;
                jobject spec = env->CallObjectMethod(builder, env->GetMethodID(specClass, "build", "()Landroid/security/keystore/KeyGenParameterSpec;"));
                if (!Ok(env) || !spec)
                    return nullptr;
                env->CallVoidMethod(gen, env->GetMethodID(genClass, "init", "(Ljava/security/spec/AlgorithmParameterSpec;)V"), spec);
                if (!Ok(env))
                    return nullptr;
                env->CallObjectMethod(gen, env->GetMethodID(genClass, "generateKey", "()Ljavax/crypto/SecretKey;"));
                if (!Ok(env))
                    return nullptr;
            }
            jmethodID getKeyId = env->GetMethodID(storeClass, "getKey", "(Ljava/lang/String;[C)Ljava/security/Key;");
            if (!Ok(env) || !getKeyId)
                return nullptr;
            jobject key = env->CallObjectMethod(store, getKeyId, alias, nullptr);
            return Ok(env) ? key : nullptr;
        }

        // Encrypts input using a Keystore-generated random IV (written to ivOut).
        bool Encrypt(JNIEnv* env, std::string const& input, std::string& ivOut, std::string& output) {
            jobject key = Key(env, true);
            if (!key)
                return false;
            jclass cipherClass = env->FindClass("javax/crypto/Cipher");
            if (!Ok(env) || !cipherClass)
                return false;
            jobject cipher = env->CallStaticObjectMethod(cipherClass, env->GetStaticMethodID(cipherClass, "getInstance", "(Ljava/lang/String;)Ljavax/crypto/Cipher;"), env->NewStringUTF("AES/GCM/NoPadding"));
            if (!Ok(env) || !cipher)
                return false;
            // Let Android Keystore generate the 12-byte GCM IV (randomized encryption is required by default).
            jmethodID initId = env->GetMethodID(cipherClass, "init", "(ILjava/security/Key;)V");
            if (!Ok(env) || !initId)
                return false;
            env->CallVoidMethod(cipher, initId, 1 /* Cipher.ENCRYPT_MODE */, key);
            if (!Ok(env))
                return false;
            jmethodID getIvId = env->GetMethodID(cipherClass, "getIV", "()[B");
            if (!Ok(env) || !getIvId)
                return false;
            auto ivBytes = (jbyteArray) env->CallObjectMethod(cipher, getIvId);
            if (!Ok(env) || !ivBytes || env->GetArrayLength(ivBytes) != IvSize)
                return false;
            ivOut.assign(IvSize, '\0');
            env->GetByteArrayRegion(ivBytes, 0, IvSize, (jbyte*) ivOut.data());
            if (!Ok(env))
                return false;
            jbyteArray inBytes = env->NewByteArray((jsize) input.size());
            if (!Ok(env) || !inBytes)
                return false;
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

        bool Decrypt(JNIEnv* env, std::string const& iv, std::string const& input, std::string& output) {
            if (iv.size() != IvSize)
                return false;
            jobject key = Key(env, false);
            if (!key)
                return false;
            jclass cipherClass = env->FindClass("javax/crypto/Cipher");
            jclass gcmClass = env->FindClass("javax/crypto/spec/GCMParameterSpec");
            if (!Ok(env) || !cipherClass || !gcmClass)
                return false;
            jobject cipher = env->CallStaticObjectMethod(cipherClass, env->GetStaticMethodID(cipherClass, "getInstance", "(Ljava/lang/String;)Ljavax/crypto/Cipher;"), env->NewStringUTF("AES/GCM/NoPadding"));
            if (!Ok(env) || !cipher)
                return false;
            jbyteArray ivBytes = env->NewByteArray(IvSize);
            if (!Ok(env) || !ivBytes)
                return false;
            env->SetByteArrayRegion(ivBytes, 0, IvSize, (jbyte const*) iv.data());
            jobject gcm = env->NewObject(gcmClass, env->GetMethodID(gcmClass, "<init>", "(I[B)V"), TagBits, ivBytes);
            if (!Ok(env) || !gcm)
                return false;
            env->CallVoidMethod(cipher, env->GetMethodID(cipherClass, "init", "(ILjava/security/Key;Ljava/security/spec/AlgorithmParameterSpec;)V"), 2 /* Cipher.DECRYPT_MODE */, key, gcm);
            if (!Ok(env))
                return false;
            jbyteArray inBytes = env->NewByteArray((jsize) input.size());
            if (!Ok(env) || !inBytes)
                return false;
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

        bool Write(char const* path, std::string const& blob) {
            int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
            if (fd < 0)
                return false;
            if (fchmod(fd, 0600) != 0) {
                close(fd);
                unlink(path);
                return false;
            }
            size_t total = 0;
            while (total < blob.size()) {
                ssize_t wrote = write(fd, blob.data() + total, blob.size() - total);
                if (wrote <= 0) {
                    close(fd);
                    unlink(path);
                    return false;
                }
                total += (size_t) wrote;
            }
            close(fd);
            return true;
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
        JniAttach jni;
        if (!jni.env) {
            logger.error("No Android runtime for the login key");
            return "";
        }
        Frame frame(jni.env);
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
        if (!Decrypt(jni.env, iv, packed, plain)) {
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
        if (text.empty())
            return false;
        JniAttach jni;
        if (!jni.env)
            return false;
        Frame frame(jni.env);
        if (!frame.ok)
            return false;
        std::string iv, packed;
        if (!Encrypt(jni.env, text, iv, packed) || iv.size() != IvSize || packed.size() < 16)
            return false;
        std::string blob;
        blob.reserve(1 + iv.size() + packed.size());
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
        if (path.empty())
            return "";
        JniAttach jni;
        if (!jni.env)
            return "";
        Frame frame(jni.env);
        if (!frame.ok)
            return "";
        std::string blob = ReadFile(path.c_str());
        if (blob.size() < 1 + IvSize + 16 || (uint8_t) blob[0] != Version) {
            if (!blob.empty())
                unlink(path.c_str());
            return "";
        }
        std::string iv = blob.substr(1, IvSize), packed = blob.substr(1 + IvSize), plain;
        if (!Decrypt(jni.env, iv, packed, plain)) {
            Wipe(plain);
            unlink(path.c_str());
            return "";
        }
        return plain;
    }

    bool SaveNamed(std::string const& name, std::string const& text) {
        auto path = Named(name);
        if (path.empty() || text.empty())
            return false;
        JniAttach jni;
        if (!jni.env)
            return false;
        Frame frame(jni.env);
        if (!frame.ok)
            return false;
        std::string iv, packed;
        if (!Encrypt(jni.env, text, iv, packed) || iv.size() != IvSize || packed.size() < 16)
            return false;
        std::string blob;
        blob.reserve(1 + iv.size() + packed.size());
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
