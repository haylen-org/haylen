#include "platform/android/AndroidAccessibilityTree.hpp"

#include <utility>

namespace haylen::platform {

AndroidAccessibilityTree::AndroidAccessibilityTree(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass tree = jni->findClass("dev/haylen/HaylenAccessibilityTree");
    updateMethod = jni->findMethod(tree, "update", "([B)V");
    announceMethod = jni->findMethod(tree, "announce", "([BZ)V");
}

void AndroidAccessibilityTree::update(std::span<const std::byte> records) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef bytes = AndroidJni::toBytes(env, std::string_view(reinterpret_cast<const char*>(records.data()), records.size()));
    jni->call(updateMethod, {{.l = bytes.get()}});
}

void AndroidAccessibilityTree::announce(std::string_view text, bool interrupt) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef bytes = AndroidJni::toBytes(env, text);
    jni->call(announceMethod, {{.l = bytes.get()}, {.z = AndroidJni::toBoolean(interrupt)}});
}

} // namespace haylen::platform
