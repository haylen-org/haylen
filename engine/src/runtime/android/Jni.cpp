#include "runtime/android/Jni.hpp"

#include <array>
#include <format>
#include <stdexcept>
#include <string>

#include "haylen/core/Log.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "varn/dataview/DataViewJni.h"
#include "varn/http/AndroidHttpBridge.h"

namespace haylen::platform::android {

Jni::Jni(JavaVM& value) : vm(value) {
    if (pthread_key_create(&attachedThreads, &Jni::detachThread) != 0) {
        throw std::runtime_error("The engine could not follow the threads that call into Java, so the engine cannot start.");
    }

    JNIEnv& env = getEnv();
    byteArrayClass = findClass("[B");
    varn::http::client::AndroidHttpBridge::publish(&vm);
    if (!varn::dataview::DataViewJni::publish(&env)) {
        throw std::runtime_error("Java refused the data views of the engine, so the engine cannot start.");
    }
}

// A thread that this class attached keeps its attachment, which the key ends when the thread exits, so no call pays for attaching and every attachment is released. A thread that Java refuses to attach cannot call into Java, which is an error of the call. Java renames a thread that attaches without a name, so each thread hands over the one that it has, which traces show.
JNIEnv& Jni::getEnv() {
    JNIEnv* env = nullptr;
    const jint state = vm.GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    if (state == JNI_OK) {
        return *env;
    }

    if (state != JNI_EDETACHED) {
        throw std::runtime_error(std::format("Java refused the environment of this thread with the code {}, so the thread cannot call into Java.", state));
    }

    std::array<char, kThreadNameSize> name{};
    pthread_getname_np(pthread_self(), name.data(), name.size());
    JavaVMAttachArgs arguments{.version = JNI_VERSION_1_6, .name = name.data(), .group = nullptr};
    const jint attached = vm.AttachCurrentThread(&env, &arguments);
    if (attached != JNI_OK) {
        throw std::runtime_error(std::format("Java could not attach this thread, which failed with the code {}, so the thread cannot call into Java.", attached));
    }

    pthread_setspecific(attachedThreads, env);
    return *env;
}

// The thread is still attached while the key ends it, so its environment still reaches the VM.
void Jni::detachThread(void* env) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        JavaVM* attached = nullptr;
        static_cast<JNIEnv*>(env)->GetJavaVM(&attached);
        attached->DetachCurrentThread();
    });
    // clang-format on
}

jclass Jni::findClass(const char* name) {
    JNIEnv& env = getEnv();
    const JavaLocalRef found(env, env.FindClass(name));
    if (found.get() == nullptr) {
        env.ExceptionDescribe();
        env.ExceptionClear();
        throw std::runtime_error(std::format("The Java class \"{}\" of the haylen library is missing, so the engine cannot start. Keep the classes of the library in the rules of R8.", name));
    }

    return static_cast<jclass>(env.NewGlobalRef(found.get()));
}

Jni::Method Jni::findMethod(jclass owner, const char* name, const char* signature) {
    JNIEnv& env = getEnv();
    const jmethodID found = env.GetStaticMethodID(owner, name, signature);
    if (found == nullptr) {
        env.ExceptionDescribe();
        env.ExceptionClear();
        throw std::runtime_error(std::format("The static Java method \"{}\" of the haylen library is missing, so the engine cannot start. Keep the classes of the library in the rules of R8.", name));
    }

    return {.owner = owner, .id = found};
}

bool Jni::call(const Method& method, std::initializer_list<jvalue> arguments) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethodA(method.owner, method.id, arguments.begin());
    return !clearException(env);
}

std::optional<bool> Jni::callBoolean(const Method& method, std::initializer_list<jvalue> arguments) {
    JNIEnv& env = getEnv();
    const jboolean result = env.CallStaticBooleanMethodA(method.owner, method.id, arguments.begin());
    if (clearException(env)) {
        return std::nullopt;
    }

    return result == JNI_TRUE;
}

JavaLocalRef<jobject> Jni::callObject(const Method& method, std::initializer_list<jvalue> arguments) {
    JNIEnv& env = getEnv();
    JavaLocalRef<jobject> result(env, env.CallStaticObjectMethodA(method.owner, method.id, arguments.begin()));
    if (clearException(env)) {
        return {env, nullptr};
    }

    return result;
}

std::optional<std::string> Jni::callText(const Method& method, std::initializer_list<jvalue> arguments) {
    JNIEnv& env = getEnv();
    const JavaLocalRef bytes(env, static_cast<jbyteArray>(env.CallStaticObjectMethodA(method.owner, method.id, arguments.begin())));
    if (clearException(env)) {
        return std::nullopt;
    }

    return toString(env, bytes.get());
}

std::optional<std::vector<std::string>> Jni::callTexts(const Method& method, std::initializer_list<jvalue> arguments) {
    JNIEnv& env = getEnv();
    const JavaLocalRef texts(env, static_cast<jobjectArray>(env.CallStaticObjectMethodA(method.owner, method.id, arguments.begin())));
    if (clearException(env)) {
        return std::nullopt;
    }

    return toStrings(env, texts.get());
}

// A pending exception would abort the next JNI call of the thread, so it goes to logcat with its stack and leaves an engine error that points there.
bool Jni::clearException(JNIEnv& env) {
    if (env.ExceptionCheck() == JNI_FALSE) {
        return false;
    }

    env.ExceptionDescribe();
    env.ExceptionClear();
    core::Log::error("Haylen hit an internal error in its Android code, whose stack logcat shows under the tag \"System.err\". Report it with that stack.");
    return true;
}

std::string Jni::toString(JNIEnv& env, jbyteArray bytes) {
    std::string result(static_cast<std::size_t>(env.GetArrayLength(bytes)), '\0');
    env.GetByteArrayRegion(bytes, 0, static_cast<jsize>(result.size()), reinterpret_cast<jbyte*>(result.data()));
    return result;
}

std::vector<std::int32_t> Jni::toInts(JNIEnv& env, jintArray values) {
    std::vector<std::int32_t> result(static_cast<std::size_t>(env.GetArrayLength(values)));
    env.GetIntArrayRegion(values, 0, static_cast<jsize>(result.size()), result.data());
    return result;
}

std::vector<float> Jni::toFloats(JNIEnv& env, jfloatArray values) {
    std::vector<float> result(static_cast<std::size_t>(env.GetArrayLength(values)));
    env.GetFloatArrayRegion(values, 0, static_cast<jsize>(result.size()), result.data());
    return result;
}

std::vector<std::string> Jni::toStrings(JNIEnv& env, jobjectArray texts) {
    const jsize count = env.GetArrayLength(texts);
    std::vector<std::string> strings;
    strings.reserve(static_cast<std::size_t>(count));
    for (jsize index = 0; index < count; ++index) {
        const JavaLocalRef text(env, static_cast<jbyteArray>(env.GetObjectArrayElement(texts, index)));
        strings.push_back(toString(env, text.get()));
    }

    return strings;
}

// A direct `ByteBuffer` that Java sliced to its remaining bytes starts at its address and ends at its capacity. Arrays are told apart first, since `GetDirectBufferAddress` takes only a `java.nio.Buffer`, and the checks of JNI abort the app when it gets an array, as Android 10 does in debuggable apps.
std::vector<std::vector<std::byte>> Jni::toBuffers(JNIEnv& env, jobjectArray buffers) const {
    const jsize count = env.GetArrayLength(buffers);
    std::vector<std::vector<std::byte>> copies(static_cast<std::size_t>(count));
    for (jsize index = 0; index < count; ++index) {
        const JavaLocalRef buffer(env, env.GetObjectArrayElement(buffers, index));
        std::vector<std::byte>& copy = copies[static_cast<std::size_t>(index)];
        if (env.IsInstanceOf(buffer.get(), byteArrayClass) == JNI_TRUE) {
            const auto array = static_cast<jbyteArray>(buffer.get());
            copy.resize(static_cast<std::size_t>(env.GetArrayLength(array)));
            env.GetByteArrayRegion(array, 0, static_cast<jsize>(copy.size()), reinterpret_cast<jbyte*>(copy.data()));
            continue;
        }

        const auto* bytes = static_cast<const std::byte*>(env.GetDirectBufferAddress(buffer.get()));
        copy.assign(bytes, bytes + env.GetDirectBufferCapacity(buffer.get()));
    }

    return copies;
}

JavaLocalRef<jbyteArray> Jni::toBytes(JNIEnv& env, std::string_view text) {
    JavaLocalRef bytes(env, env.NewByteArray(static_cast<jsize>(text.size())));
    if (bytes.get() == nullptr) {
        clearException(env);
        throw std::runtime_error("Java has no memory for an array of " + std::to_string(text.size()) + " bytes.");
    }

    env.SetByteArrayRegion(bytes.get(), 0, static_cast<jsize>(text.size()), reinterpret_cast<const jbyte*>(text.data()));
    return bytes;
}

JavaLocalRef<jfloatArray> Jni::toFloatArray(JNIEnv& env, std::span<const float> values) {
    JavaLocalRef array(env, env.NewFloatArray(static_cast<jsize>(values.size())));
    if (array.get() == nullptr) {
        clearException(env);
        throw std::runtime_error("Java has no memory for an array of " + std::to_string(values.size()) + " numbers.");
    }

    env.SetFloatArrayRegion(array.get(), 0, static_cast<jsize>(values.size()), values.data());
    return array;
}

JavaLocalRef<jobjectArray> Jni::toByteArrays(JNIEnv& env, std::span<const std::vector<std::byte>> buffers) const {
    JavaLocalRef arrays(env, env.NewObjectArray(static_cast<jsize>(buffers.size()), byteArrayClass, nullptr));
    if (arrays.get() == nullptr) {
        clearException(env);
        throw std::runtime_error("Java has no memory for a list of " + std::to_string(buffers.size()) + " buffers.");
    }

    for (std::size_t index = 0; index < buffers.size(); ++index) {
        const JavaLocalRef array = toBytes(env, std::string_view(reinterpret_cast<const char*>(buffers[index].data()), buffers[index].size()));
        env.SetObjectArrayElement(arrays.get(), static_cast<jsize>(index), array.get());
    }

    return arrays;
}

JavaLocalRef<jlongArray> Jni::toViewHandles(JNIEnv& env, std::span<const varn::dataview::DataView> views) {
    JavaLocalRef handles(env, env.NewLongArray(static_cast<jsize>(views.size())));
    if (handles.get() == nullptr) {
        clearException(env);
        throw std::runtime_error("Java has no memory for a list of " + std::to_string(views.size()) + " data views.");
    }

    for (std::size_t index = 0; index < views.size(); ++index) {
        const auto handle = static_cast<jlong>(reinterpret_cast<std::uintptr_t>(views[index].handle()));
        env.SetLongArrayRegion(handles.get(), static_cast<jsize>(index), 1, &handle);
    }

    return handles;
}

jlong Jni::shareView(jlong handle) noexcept {
    auto* lent = reinterpret_cast<varn_dataview*>(static_cast<std::uintptr_t>(handle));
    return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(varn::dataview::DataView::share(lent).detach()));
}

} // namespace haylen::platform::android
