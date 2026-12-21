#include "platform/android/JavaBridge.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/ScreenRelay.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "varn/dataview/DataViewJni.h"
#include "varn/http/AndroidHttpBridge.h"

namespace haylen::platform {

JavaVM* JavaBridge::javaVm = nullptr;
pthread_key_t JavaBridge::attachedThreads{};
std::vector<std::string>& JavaBridge::plugins = *new std::vector<std::string>();
jclass JavaBridge::byteArrayClass = nullptr;
jclass JavaBridge::bridgeClass = nullptr;
jmethodID JavaBridge::dispatchMethod = nullptr;
jmethodID JavaBridge::cancelMethod = nullptr;
jclass JavaBridge::pluginsClass = nullptr;
jmethodID JavaBridge::reportErrorMethod = nullptr;
jclass JavaBridge::textInputClass = nullptr;
jmethodID JavaBridge::editMethod = nullptr;
jmethodID JavaBridge::finishMethod = nullptr;
jmethodID JavaBridge::setVisibleFieldsMethod = nullptr;
jmethodID JavaBridge::submitFormMethod = nullptr;
jmethodID JavaBridge::showEditMenuMethod = nullptr;
jmethodID JavaBridge::hideEditMenuMethod = nullptr;
jclass JavaBridge::activityClass = nullptr;
jmethodID JavaBridge::lockOrientationMethod = nullptr;
jclass JavaBridge::turnScreenClass = nullptr;
jmethodID JavaBridge::showTurnScreenMethod = nullptr;
jmethodID JavaBridge::hideTurnScreenMethod = nullptr;
jmethodID JavaBridge::setStatusBarMethod = nullptr;
jmethodID JavaBridge::setSystemGesturesMethod = nullptr;
jmethodID JavaBridge::keepScreenOnMethod = nullptr;
jmethodID JavaBridge::captureBackMethod = nullptr;
jmethodID JavaBridge::systemInfoMethod = nullptr;
jmethodID JavaBridge::rumbleGamepadMethod = nullptr;
jmethodID JavaBridge::setClipboardMethod = nullptr;
jmethodID JavaBridge::clipboardMethod = nullptr;
jmethodID JavaBridge::networkRequirementMethod = nullptr;
jmethodID JavaBridge::developmentServerMethod = nullptr;
jmethodID JavaBridge::launchArgumentsMethod = nullptr;
jclass JavaBridge::outputsClass = nullptr;
jmethodID JavaBridge::openOutputMethod = nullptr;
jmethodID JavaBridge::closeOutputMethod = nullptr;
jclass JavaBridge::networkClass = nullptr;
jmethodID JavaBridge::localNetworkAllowedMethod = nullptr;
jclass JavaBridge::screensClass = nullptr;
jmethodID JavaBridge::openScreenMethod = nullptr;
jmethodID JavaBridge::cancelScreenMethod = nullptr;
jclass JavaBridge::accessibilityClass = nullptr;
jmethodID JavaBridge::updateAccessibilityMethod = nullptr;
jmethodID JavaBridge::announceMethod = nullptr;
jclass JavaBridge::backgroundAudioClass = nullptr;
jmethodID JavaBridge::backgroundAudioDeclaredMethod = nullptr;
jmethodID JavaBridge::setBackgroundAudioMethod = nullptr;
jclass JavaBridge::backgroundHoldsClass = nullptr;
jmethodID JavaBridge::beginBackgroundHoldsMethod = nullptr;
jmethodID JavaBridge::endBackgroundHoldsMethod = nullptr;
jmethodID JavaBridge::relaunchingMethod = nullptr;
std::atomic<bool> JavaBridge::accessibilityWanted{false};

jint JavaBridge::load(JavaVM* vm) {
    JNIEnv* env = nullptr;
    vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    javaVm = vm;
    pthread_key_create(&attachedThreads, &JavaBridge::detachThread);

    // A class or a method that is missing, such as one that R8 removed, stops the load with an engine error that names it, so no call ever runs with an exception pending.
    byteArrayClass = findClass(*env, "[B");
    bridgeClass = findClass(*env, "dev/haylen/HaylenBridge");
    pluginsClass = findClass(*env, "dev/haylen/HaylenPlugins");
    textInputClass = findClass(*env, "dev/haylen/HaylenTextInput");
    activityClass = findClass(*env, "dev/haylen/HaylenActivity");
    screensClass = findClass(*env, "dev/haylen/HaylenScreens");
    accessibilityClass = findClass(*env, "dev/haylen/HaylenAccessibilityTree");
    backgroundAudioClass = findClass(*env, "dev/haylen/HaylenBackgroundAudio");
    backgroundHoldsClass = findClass(*env, "dev/haylen/HaylenBackgroundHolds");
    networkClass = findClass(*env, "dev/haylen/HaylenNetwork");
    outputsClass = findClass(*env, "dev/haylen/HaylenOutputs");
    turnScreenClass = findClass(*env, "dev/haylen/HaylenTurnScreen");
    if (byteArrayClass == nullptr || bridgeClass == nullptr || pluginsClass == nullptr || textInputClass == nullptr || activityClass == nullptr || screensClass == nullptr || accessibilityClass == nullptr || backgroundAudioClass == nullptr || backgroundHoldsClass == nullptr || networkClass == nullptr || outputsClass == nullptr || turnScreenClass == nullptr) {
        return JNI_ERR;
    }

    dispatchMethod = findMethod(*env, bridgeClass, "dispatch", "(J[B[B[[B[J)V");
    cancelMethod = findMethod(*env, bridgeClass, "cancel", "(J)V");
    reportErrorMethod = findMethod(*env, pluginsClass, "reportError", "([B)V");
    editMethod = findMethod(*env, textInputClass, "edit", "([B)V");
    finishMethod = findMethod(*env, textInputClass, "finish", "()V");
    setVisibleFieldsMethod = findMethod(*env, textInputClass, "setVisibleFields", "([B)V");
    submitFormMethod = findMethod(*env, textInputClass, "submitForm", "()V");
    showEditMenuMethod = findMethod(*env, textInputClass, "showEditMenu", "([B)V");
    hideEditMenuMethod = findMethod(*env, textInputClass, "hideEditMenu", "()V");
    lockOrientationMethod = findMethod(*env, activityClass, "lockOrientation", "(I)V");
    setStatusBarMethod = findMethod(*env, activityClass, "setStatusBar", "(I)V");
    setSystemGesturesMethod = findMethod(*env, activityClass, "setSystemGestures", "(I)V");
    keepScreenOnMethod = findMethod(*env, activityClass, "keepScreenOn", "(Z)V");
    captureBackMethod = findMethod(*env, activityClass, "captureBack", "(Z)V");
    systemInfoMethod = findMethod(*env, activityClass, "systemInfo", "()[B");
    rumbleGamepadMethod = findMethod(*env, activityClass, "rumbleGamepad", "(IFFJ)V");
    setClipboardMethod = findMethod(*env, activityClass, "setClipboard", "([B)[B");
    clipboardMethod = findMethod(*env, activityClass, "clipboard", "()[B");
    networkRequirementMethod = findMethod(*env, activityClass, "networkRequirement", "()[B");
    developmentServerMethod = findMethod(*env, activityClass, "developmentServer", "()[B");
    launchArgumentsMethod = findMethod(*env, activityClass, "launchArguments", "()[[B");
    relaunchingMethod = findMethod(*env, activityClass, "isRelaunching", "(Landroid/app/Activity;)Z");
    openScreenMethod = findMethod(*env, screensClass, "open", "(J[B[B[B[[B[J[BZ)V");
    cancelScreenMethod = findMethod(*env, screensClass, "cancel", "(J)V");
    updateAccessibilityMethod = findMethod(*env, accessibilityClass, "update", "([B)V");
    announceMethod = findMethod(*env, accessibilityClass, "announce", "([BZ)V");
    backgroundAudioDeclaredMethod = findMethod(*env, backgroundAudioClass, "isDeclared", "()Z");
    setBackgroundAudioMethod = findMethod(*env, backgroundAudioClass, "setEnabled", "(Z)V");
    beginBackgroundHoldsMethod = findMethod(*env, backgroundHoldsClass, "begin", "()Z");
    endBackgroundHoldsMethod = findMethod(*env, backgroundHoldsClass, "end", "()V");
    localNetworkAllowedMethod = findMethod(*env, networkClass, "isLocalNetworkAllowed", "()Z");
    openOutputMethod = findMethod(*env, outputsClass, "open", "(II[B)V");
    closeOutputMethod = findMethod(*env, outputsClass, "close", "(I)V");
    showTurnScreenMethod = findMethod(*env, turnScreenClass, "show", "(IIIII)V");
    hideTurnScreenMethod = findMethod(*env, turnScreenClass, "hide", "()V");
    const jmethodID idsMethod = findMethod(*env, pluginsClass, "ids", "()[B");
    const jmethodID attachNativeMethod = findMethod(*env, bridgeClass, "attachNative", "()V");

    for (const jmethodID method : {dispatchMethod, cancelMethod, reportErrorMethod, editMethod, finishMethod, setVisibleFieldsMethod, submitFormMethod, showEditMenuMethod, hideEditMenuMethod, lockOrientationMethod, setStatusBarMethod, setSystemGesturesMethod, keepScreenOnMethod, captureBackMethod, systemInfoMethod, rumbleGamepadMethod, setClipboardMethod, clipboardMethod, networkRequirementMethod, developmentServerMethod, launchArgumentsMethod, openScreenMethod, cancelScreenMethod, updateAccessibilityMethod, announceMethod, backgroundAudioDeclaredMethod, setBackgroundAudioMethod, beginBackgroundHoldsMethod, endBackgroundHoldsMethod, localNetworkAllowedMethod, relaunchingMethod, openOutputMethod, closeOutputMethod, showTurnScreenMethod, hideTurnScreenMethod, idsMethod, attachNativeMethod}) {
        if (method == nullptr) {
            return JNI_ERR;
        }
    }

    // The plugins load when the process starts, before any activity loads this library, so their list is final here.
    const JavaLocalRef ids(*env, static_cast<jbyteArray>(env->CallStaticObjectMethod(pluginsClass, idsMethod)));
    if (!clearException(*env)) {
        plugins = core::Json::parse(toString(*env, ids.get())).get<std::vector<std::string>>();
    }

    varn::http::client::AndroidHttpBridge::publish(vm);

    if (!varn::dataview::DataViewJni::publish(env)) {
        return JNI_ERR;
    }

    // The events that Java kept until this library loaded reach the bridge relay now, which keeps them for the first app.
    env->CallStaticVoidMethod(bridgeClass, attachNativeMethod);
    if (clearException(*env)) {
        return JNI_ERR;
    }

    return JNI_VERSION_1_6;
}

jclass JavaBridge::findClass(JNIEnv& env, const char* name) {
    const JavaLocalRef found(env, env.FindClass(name));
    if (found.get() == nullptr) {
        env.ExceptionDescribe();
        env.ExceptionClear();
        core::Log::error("The Java class \"{}\" of the haylen library is missing, so the engine cannot start. Keep the classes of the library in the rules of R8.", name);
        return nullptr;
    }

    return static_cast<jclass>(env.NewGlobalRef(found.get()));
}

jmethodID JavaBridge::findMethod(JNIEnv& env, jclass owner, const char* name, const char* signature) {
    const jmethodID found = env.GetStaticMethodID(owner, name, signature);
    if (found == nullptr) {
        env.ExceptionDescribe();
        env.ExceptionClear();
        core::Log::error("The static Java method \"{}\" of the haylen library is missing, so the engine cannot start. Keep the classes of the library in the rules of R8.", name);
    }

    return found;
}

void JavaBridge::dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views) {
    JNIEnv& env = getEnv();
    {
        const JavaLocalRef methodBytes = toBytes(env, method);
        const JavaLocalRef paramsBytes = toBytes(env, paramsJson);
        const JavaLocalRef arrays = toByteArrays(env, buffers);
        const JavaLocalRef handles = toViewHandles(env, views);
        env.CallStaticVoidMethod(bridgeClass, dispatchMethod, static_cast<jlong>(id), methodBytes.get(), paramsBytes.get(), arrays.get(), handles.get());
    }

    // A call that the Java registry never took would wait forever, so it fails at once.
    if (clearException(env)) {
        const std::string message = "The call \"" + std::string(method) + "\" failed, because its Android code threw an exception, whose stack logcat shows under the tag \"System.err\".";
        BridgeRelay::resolve(id, false, core::Json{{"message", message}, {"code", "exception"}}.dump());
    }
}

void JavaBridge::cancel(std::uint64_t id) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(bridgeClass, cancelMethod, static_cast<jlong>(id));
    clearException(env);
}

void JavaBridge::reportError(std::string_view reportJson) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(pluginsClass, reportErrorMethod, toBytes(env, reportJson).get());
    clearException(env);
}

const std::vector<std::string>& JavaBridge::getPlugins() noexcept {
    return plugins;
}

void JavaBridge::editText(std::string_view fieldJson) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(textInputClass, editMethod, toBytes(env, fieldJson).get());
    clearException(env);
}

void JavaBridge::finishText() {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(textInputClass, finishMethod);
    clearException(env);
}

void JavaBridge::setVisibleTextFields(std::string_view fieldsJson) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(textInputClass, setVisibleFieldsMethod, toBytes(env, fieldsJson).get());
    clearException(env);
}

void JavaBridge::submitForm() {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(textInputClass, submitFormMethod);
    clearException(env);
}

void JavaBridge::showEditMenu(std::string_view menuJson) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(textInputClass, showEditMenuMethod, toBytes(env, menuJson).get());
    clearException(env);
}

void JavaBridge::hideEditMenu() {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(textInputClass, hideEditMenuMethod);
    clearException(env);
}

void JavaBridge::lockOrientation(int value) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(activityClass, lockOrientationMethod, static_cast<jint>(value));
    clearException(env);
}

void JavaBridge::showTurnScreen(int orientation, const std::array<std::int32_t, 4>& colors) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(turnScreenClass, showTurnScreenMethod, static_cast<jint>(orientation), colors[0], colors[1], colors[2], colors[3]);
    clearException(env);
}

void JavaBridge::hideTurnScreen() {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(turnScreenClass, hideTurnScreenMethod);
    clearException(env);
}

void JavaBridge::setStatusBar(int value) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(activityClass, setStatusBarMethod, static_cast<jint>(value));
    clearException(env);
}

void JavaBridge::setSystemGestures(int value) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(activityClass, setSystemGesturesMethod, static_cast<jint>(value));
    clearException(env);
}

void JavaBridge::keepScreenOn(bool value) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(activityClass, keepScreenOnMethod, static_cast<jboolean>(value ? JNI_TRUE : JNI_FALSE));
    clearException(env);
}

void JavaBridge::captureBack(bool value) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(activityClass, captureBackMethod, static_cast<jboolean>(value ? JNI_TRUE : JNI_FALSE));
    clearException(env);
}

// The device reports nothing when Java fails, so every value of the info stays unknown.
std::string JavaBridge::getSystemInfo() {
    JNIEnv& env = getEnv();
    return callText(env, activityClass, systemInfoMethod, "{}");
}

SystemAnswer JavaBridge::setClipboard(std::string_view text) {
    JNIEnv& env = getEnv();
    const JavaLocalRef answer(env, static_cast<jbyteArray>(env.CallStaticObjectMethod(activityClass, setClipboardMethod, toBytes(env, text).get())));

    if (clearException(env)) {
        return {.state = SystemAnswer::State::Unsupported, .message = "The clipboard could not be written, because Java failed."};
    }

    return SystemAnswer::fromJson(core::Json::parse(toString(env, answer.get()), nullptr, false));
}

std::string JavaBridge::getClipboard() {
    JNIEnv& env = getEnv();
    return callText(env, activityClass, clipboardMethod, "");
}

std::string JavaBridge::getNetworkRequirement() {
    JNIEnv& env = getEnv();
    return callText(env, activityClass, networkRequirementMethod, "");
}

std::string JavaBridge::getDevelopmentServer() {
    JNIEnv& env = getEnv();
    return callText(env, activityClass, developmentServerMethod, "");
}

std::vector<std::string> JavaBridge::getLaunchArguments() {
    JNIEnv& env = getEnv();
    const JavaLocalRef arguments(env, static_cast<jobjectArray>(env.CallStaticObjectMethod(activityClass, launchArgumentsMethod)));
    if (clearException(env)) {
        return {};
    }

    return toStrings(env, arguments.get());
}

// The ids of the displays of Android are the numbers that the display manager gives them.
void JavaBridge::openOutput(std::uint32_t number, std::string_view display, std::string_view title) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(outputsClass, openOutputMethod, static_cast<jint>(number), static_cast<jint>(std::stoi(std::string(display))), toBytes(env, title).get());

    if (clearException(env)) {
        AndroidOutputs::receiveEnding(number, Output::Ending::Unsupported, "The activity could not open the presentation of the output.");
    }
}

void JavaBridge::closeOutput(std::uint32_t number) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(outputsClass, closeOutputMethod, static_cast<jint>(number));
    clearException(env);
}

// A call that Java failed counts as allowed, so a failure explains nothing it cannot tell.
bool JavaBridge::isLocalNetworkAllowed() {
    JNIEnv& env = getEnv();
    const jboolean allowed = env.CallStaticBooleanMethod(networkClass, localNetworkAllowedMethod);
    return clearException(env) || allowed == JNI_TRUE;
}

bool JavaBridge::isRelaunching(jobject activity) {
    JNIEnv& env = getEnv();
    const jboolean relaunching = env.CallStaticBooleanMethod(activityClass, relaunchingMethod, activity);
    if (clearException(env)) {
        return false;
    }

    return relaunching == JNI_TRUE;
}

void JavaBridge::rumbleGamepad(std::int32_t device, float low, float high, std::int64_t milliseconds) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(activityClass, rumbleGamepadMethod, static_cast<jint>(device), static_cast<jfloat>(low), static_cast<jfloat>(high), static_cast<jlong>(milliseconds));
    clearException(env);
}

void JavaBridge::updateAccessibility(std::span<const std::byte> records) {
    JNIEnv& env = getEnv();
    const std::string_view bytes(reinterpret_cast<const char*>(records.data()), records.size());
    env.CallStaticVoidMethod(accessibilityClass, updateAccessibilityMethod, toBytes(env, bytes).get());
    clearException(env);
}

void JavaBridge::announce(std::string_view text, bool interrupt) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(accessibilityClass, announceMethod, toBytes(env, text).get(), static_cast<jboolean>(interrupt ? JNI_TRUE : JNI_FALSE));
    clearException(env);
}

bool JavaBridge::isBackgroundAudioDeclared() {
    JNIEnv& env = getEnv();
    const jboolean declared = env.CallStaticBooleanMethod(backgroundAudioClass, backgroundAudioDeclaredMethod);
    if (clearException(env)) {
        return false;
    }

    return declared == JNI_TRUE;
}

void JavaBridge::setBackgroundAudio(bool value) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(backgroundAudioClass, setBackgroundAudioMethod, value ? JNI_TRUE : JNI_FALSE);
    clearException(env);
}

bool JavaBridge::beginBackgroundHolds() {
    JNIEnv& env = getEnv();
    const jboolean given = env.CallStaticBooleanMethod(backgroundHoldsClass, beginBackgroundHoldsMethod);
    if (clearException(env)) {
        return false;
    }

    return given == JNI_TRUE;
}

void JavaBridge::endBackgroundHolds() {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(backgroundHoldsClass, endBackgroundHoldsMethod);
    clearException(env);
}

void JavaBridge::openScreen(const ScreenRequest& request) {
    JNIEnv& env = getEnv();
    {
        const JavaLocalRef plugin = toBytes(env, request.plugin);
        const JavaLocalRef screen = toBytes(env, request.screen);
        const JavaLocalRef params = toBytes(env, request.params.json.dump());
        const JavaLocalRef buffers = toByteArrays(env, request.params.buffers);
        const JavaLocalRef handles = toViewHandles(env, request.params.views);
        const JavaLocalRef state = toBytes(env, request.state.dump());
        env.CallStaticVoidMethod(screensClass, openScreenMethod, static_cast<jlong>(request.id), plugin.get(), screen.get(), params.get(), buffers.get(), handles.get(), state.get(), static_cast<jboolean>(request.opaque ? JNI_TRUE : JNI_FALSE));
    }

    if (clearException(env)) {
        ScreenRelay::finish(request.id, false, core::Json{{"message", "The screen \"" + request.plugin + "." + request.screen + "\" failed, because its Android code threw an exception, whose stack logcat shows under the tag \"System.err\"."}, {"code", "exception"}}.dump());
    }
}

void JavaBridge::cancelScreen(std::uint64_t id) {
    JNIEnv& env = getEnv();
    env.CallStaticVoidMethod(screensClass, cancelScreenMethod, static_cast<jlong>(id));
    clearException(env);
}

// A pending exception would abort the next JNI call of the thread, so it goes to logcat with its stack and leaves an engine error that points there. Returns whether the method left one.
bool JavaBridge::clearException(JNIEnv& env) {
    if (env.ExceptionCheck() == JNI_FALSE) {
        return false;
    }

    env.ExceptionDescribe();
    env.ExceptionClear();
    core::Log::error("Haylen hit an internal error in its Android code, whose stack logcat shows under the tag \"System.err\". Report it with that stack.");
    return true;
}

std::string JavaBridge::toString(JNIEnv& env, jbyteArray bytes) {
    std::string result(static_cast<std::size_t>(env.GetArrayLength(bytes)), '\0');
    env.GetByteArrayRegion(bytes, 0, static_cast<jsize>(result.size()), reinterpret_cast<jbyte*>(result.data()));
    return result;
}

std::vector<std::int32_t> JavaBridge::toInts(JNIEnv& env, jintArray values) {
    std::vector<std::int32_t> result(static_cast<std::size_t>(env.GetArrayLength(values)));
    env.GetIntArrayRegion(values, 0, static_cast<jsize>(result.size()), result.data());
    return result;
}

std::vector<float> JavaBridge::toFloats(JNIEnv& env, jfloatArray values) {
    std::vector<float> result(static_cast<std::size_t>(env.GetArrayLength(values)));
    env.GetFloatArrayRegion(values, 0, static_cast<jsize>(result.size()), result.data());
    return result;
}

std::vector<std::string> JavaBridge::toStrings(JNIEnv& env, jobjectArray texts) {
    const jsize count = env.GetArrayLength(texts);
    std::vector<std::string> strings;
    strings.reserve(static_cast<std::size_t>(count));
    for (jsize index = 0; index < count; ++index) {
        const JavaLocalRef text(env, static_cast<jbyteArray>(env.GetObjectArrayElement(texts, index)));
        strings.push_back(toString(env, text.get()));
    }

    return strings;
}

// A direct `ByteBuffer` that Java sliced to its remaining bytes starts at its address and ends at its capacity, and anything else is a byte array.
// A buffer is a `byte[]` or a direct `ByteBuffer`. Arrays are told apart first, since `GetDirectBufferAddress` takes only a `java.nio.Buffer`, and the checks of JNI abort the app when it gets an array, as Android 10 does in debuggable apps.
std::vector<std::vector<std::byte>> JavaBridge::toBuffers(JNIEnv& env, jobjectArray buffers) {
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

// Java may run out of memory for an array, which leaves `OutOfMemoryError` pending, so the exception is cleared and the call fails in C++ before any other call into Java.
JavaLocalRef<jbyteArray> JavaBridge::toBytes(JNIEnv& env, std::string_view text) {
    JavaLocalRef bytes(env, env.NewByteArray(static_cast<jsize>(text.size())));
    if (bytes.get() == nullptr) {
        clearException(env);
        throw std::runtime_error("Java has no memory for an array of " + std::to_string(text.size()) + " bytes.");
    }

    env.SetByteArrayRegion(bytes.get(), 0, static_cast<jsize>(text.size()), reinterpret_cast<const jbyte*>(text.data()));
    return bytes;
}

JavaLocalRef<jobjectArray> JavaBridge::toByteArrays(JNIEnv& env, std::span<const std::vector<std::byte>> buffers) {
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

JavaLocalRef<jlongArray> JavaBridge::toViewHandles(JNIEnv& env, std::span<const varn::dataview::DataView> views) {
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

jlong JavaBridge::shareView(jlong handle) noexcept {
    auto* lent = reinterpret_cast<varn_dataview*>(static_cast<std::uintptr_t>(handle));
    return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(varn::dataview::DataView::share(lent).detach()));
}

std::string JavaBridge::callText(JNIEnv& env, jclass owner, jmethodID method, std::string_view fallback) {
    const JavaLocalRef bytes(env, static_cast<jbyteArray>(env.CallStaticObjectMethod(owner, method)));

    if (clearException(env)) {
        return std::string(fallback);
    }

    return toString(env, bytes.get());
}

// A thread that this class attached keeps its attachment, which the key ends when the thread exits, so no call pays for attaching and every attachment is released. A thread that Java refuses to attach cannot call into Java, which is an error of the call.
JNIEnv& JavaBridge::getEnv() {
    JNIEnv* env = nullptr;
    const jint state = javaVm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    if (state == JNI_OK) {
        return *env;
    }

    if (state != JNI_EDETACHED) {
        throw std::runtime_error(std::format("Java refused the environment of this thread with the code {}, so the thread cannot call into Java.", state));
    }

    const jint attached = javaVm->AttachCurrentThread(&env, nullptr);
    if (attached != JNI_OK) {
        throw std::runtime_error(std::format("Java could not attach this thread, which failed with the code {}, so the thread cannot call into Java.", attached));
    }

    pthread_setspecific(attachedThreads, env);
    return *env;
}

void JavaBridge::detachThread(void*) {
    BoundaryGuard::run(__func__, [&] { javaVm->DetachCurrentThread(); });
}

} // namespace haylen::platform
