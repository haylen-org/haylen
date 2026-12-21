#include "runtime/android/AccessibilityTree.hpp"

#include <utility>

namespace haylen::platform::android {

AccessibilityTree::AccessibilityTree(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass tree = jni->findClass("dev/haylen/HaylenAccessibilityTree");
    updateMethod = jni->findMethod(tree, "update", "([B)V");
    announceMethod = jni->findMethod(tree, "announce", "([BZ)V");
}

void AccessibilityTree::update(std::span<const std::byte> records) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef bytes = Jni::toBytes(env, std::string_view(reinterpret_cast<const char*>(records.data()), records.size()));
    jni->call(updateMethod, {{.l = bytes.get()}});
}

void AccessibilityTree::announce(std::string_view text, bool interrupt) {
    JNIEnv& env = jni->getEnv();
    const JavaLocalRef bytes = Jni::toBytes(env, text);
    jni->call(announceMethod, {{.l = bytes.get()}, {.z = Jni::toBoolean(interrupt)}});
}

} // namespace haylen::platform::android
