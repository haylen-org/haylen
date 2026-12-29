#pragma once

#include <jni.h>
#include <pthread.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "runtime/android/JavaLocalRef.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform::android {

// The pieces of JNI that every capability of Android shares: the Java VM with the threads that it attaches, the lookups of the classes and static methods of the `haylen` library, the calls into them and the conversions of what crosses. Each capability looks its own Java class up through it while the runtime provides its services, which `JNI_OnLoad` does while the class loader of the app is in reach. A native thread attaches to the Java VM the first time it calls Java and detaches when it ends. An exception that a Java method throws never stays pending: it is logged with its stack and cleared, and the call answers that it failed.
class Jni final {
  public:
    // A static method of a class of the library.
    struct Method {
        jclass owner = nullptr;
        jmethodID id = nullptr;
    };

    // Hands the VM to the HTTP transport and the data views of Varn. Throws `std::runtime_error` when Java refuses them.
    explicit Jni(JavaVM& value);

    Jni(const Jni&) = delete;
    Jni& operator=(const Jni&) = delete;

    // The environment of this thread, which attaches the thread the first time. Throws `std::runtime_error` when Java refuses the thread.
    [[nodiscard]] JNIEnv& getEnv();

    // Return a global reference to a class of the library, and a static method of it. Each throws `std::runtime_error` with a sentence that names what is missing, such as a class that R8 removed, so no call ever runs with an exception pending.
    [[nodiscard]] jclass findClass(const char* name);
    [[nodiscard]] Method findMethod(jclass owner, const char* name, const char* signature);

    // Call a static method with its arguments. The first returns false when the method threw, and the others return nothing then.
    bool call(const Method& method, std::initializer_list<jvalue> arguments = {});
    [[nodiscard]] std::optional<bool> callBoolean(const Method& method, std::initializer_list<jvalue> arguments = {});

    // Returns the object that the method returns, which is empty when the method threw or returned null.
    [[nodiscard]] JavaLocalRef<jobject> callObject(const Method& method, std::initializer_list<jvalue> arguments = {});

    // Return the text of a byte array, or the texts of an array of byte arrays, that the method returns.
    [[nodiscard]] std::optional<std::string> callText(const Method& method, std::initializer_list<jvalue> arguments = {});
    [[nodiscard]] std::optional<std::vector<std::string>> callTexts(const Method& method, std::initializer_list<jvalue> arguments = {});

    // Text crosses JNI as UTF-8 bytes, because the JNI string functions use a modified UTF-8 that breaks characters outside the Basic Multilingual Plane, such as emoji. Java may run out of memory for an array, which throws `std::runtime_error` before any other call into Java.
    [[nodiscard]] static JavaLocalRef<jbyteArray> toBytes(JNIEnv& env, std::string_view text);
    [[nodiscard]] static std::string toString(JNIEnv& env, jbyteArray bytes);

    [[nodiscard]] static JavaLocalRef<jfloatArray> toFloatArray(JNIEnv& env, std::span<const float> values);

    // Copy an array of integers or of floats that Java hands over.
    [[nodiscard]] static std::vector<std::int32_t> toInts(JNIEnv& env, jintArray values);
    [[nodiscard]] static std::vector<float> toFloats(JNIEnv& env, jfloatArray values);

    // Reads an array of texts that Java hands over as UTF-8 byte arrays.
    [[nodiscard]] static std::vector<std::string> toStrings(JNIEnv& env, jobjectArray texts);

    // Copies the buffers that Java hands over, each a byte array or a direct `ByteBuffer`, once, and hands buffers to Java as byte arrays.
    [[nodiscard]] std::vector<std::vector<std::byte>> toBuffers(JNIEnv& env, jobjectArray buffers) const;
    [[nodiscard]] JavaLocalRef<jobjectArray> toByteArrays(JNIEnv& env, std::span<const std::vector<std::byte>> buffers) const;

    // Lends Java the handle of each view, which stays alive until the call into Java returns, so Java takes references of its own through `shareView`.
    [[nodiscard]] static JavaLocalRef<jlongArray> toViewHandles(JNIEnv& env, std::span<const varn::dataview::DataView> views);

    // Takes another reference to the view of a handle that the engine lends to Java, and hands it to Java.
    [[nodiscard]] static jlong shareView(jlong handle) noexcept;

    [[nodiscard]] static constexpr jboolean toBoolean(bool value) noexcept {
        return static_cast<jboolean>(value ? JNI_TRUE : JNI_FALSE);
    }

    // Logs and clears the exception that a call left pending, and returns whether it left one.
    static bool clearException(JNIEnv& env);

  private:
    // Linux keeps the name of a thread in 16 bytes, the last one of which ends it.
    static constexpr std::size_t kThreadNameSize = 16;

    static void detachThread(void* env);

    JavaVM& vm;
    pthread_key_t attachedThreads{};
    jclass byteArrayClass = nullptr;
};

} // namespace haylen::platform::android
