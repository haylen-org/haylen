// The JNI entry points of the runtime: `JNI_OnLoad` and the native methods of the Java classes of the `haylen` Android library, which the virtual machine looks up by their JNI names in the exports of the library, so they hold no class and each one forwards to a class through the guard of the entries from other languages. No C++ code calls them, so they all live in this file, and every library that links the runtime takes its `JNI_OnLoad`, which keeps the whole file in the library.
#include <jni.h>

#include <cstdint>
#include <string>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/ScreenRelay.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "runtime/android/Accessibility.hpp"
#include "runtime/android/AccessibilityTree.hpp"
#include "runtime/android/Activity.hpp"
#include "runtime/android/BackgroundTime.hpp"
#include "runtime/android/BatteryStatus.hpp"
#include "runtime/android/Context.hpp"
#include "runtime/android/DeviceInfo.hpp"
#include "runtime/android/Displays.hpp"
#include "runtime/android/FrameReleases.hpp"
#include "runtime/android/Gamepads.hpp"
#include "runtime/android/Jni.hpp"
#include "runtime/android/Keys.hpp"
#include "runtime/android/MainThread.hpp"
#include "runtime/android/MouseWheel.hpp"
#include "runtime/android/NativeViews.hpp"
#include "runtime/android/Outputs.hpp"
#include "runtime/android/PluginBackgroundTasks.hpp"
#include "runtime/android/PluginDisplays.hpp"
#include "runtime/android/Pointer.hpp"
#include "runtime/android/Runtime.hpp"
#include "runtime/android/Streams.hpp"
#include "runtime/android/TextInput.hpp"
#include "runtime/android/ThermalStatus.hpp"

extern "C" {

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    return haylen::platform::BoundaryGuard::run(__func__, JNI_ERR, [&] { return haylen::platform::android::Runtime::load(*vm); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBridge_nativeResolve(JNIEnv* env, jclass, jlong call, jboolean ok, jbyteArray result, jobjectArray buffers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(static_cast<std::uint64_t>(call), ok == JNI_TRUE, haylen::platform::android::Jni::toString(*env, result), haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Jni>().toBuffers(*env, buffers)); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenPayload_nativeShare(JNIEnv*, jclass, jlong handle) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::android::Jni::shareView(handle); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBridge_nativeEmit(JNIEnv* env, jclass, jbyteArray event, jbyteArray payload, jobjectArray buffers, jboolean retain, jboolean batched) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getBridgeRelay().emitOrKeep({.name = haylen::platform::android::Jni::toString(*env, event), .json = haylen::platform::android::Jni::toString(*env, payload), .buffers = haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Jni>().toBuffers(*env, buffers), .options = {.retain = retain == JNI_TRUE, .batched = batched == JNI_TRUE}}); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenBridge_nativeAddListener(JNIEnv* env, jclass, jbyteArray event) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return static_cast<jlong>(haylen::platform::Process::getCurrent().getNativeReplies().getNativeEvents().add(haylen::platform::android::Jni::toString(*env, event))); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBridge_nativeRemoveListener(JNIEnv*, jclass, jlong listener) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getNativeEvents().remove(static_cast<std::uint64_t>(listener)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBackgroundHolds_nativeExpired(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::BackgroundTime>().expire(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOverlayLayer_nativeReserveInsets(JNIEnv* env, jclass, jbyteArray key, jint left, jint top, jint right, jint bottom) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeOverlays().reserveInsets(haylen::platform::android::Jni::toString(*env, key), {.left = static_cast<float>(left), .top = static_cast<float>(top), .right = static_cast<float>(right), .bottom = static_cast<float>(bottom)}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOverlayLayer_nativeReleaseInsets(JNIEnv* env, jclass, jbyteArray key) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeOverlays().releaseInsets(haylen::platform::android::Jni::toString(*env, key)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimePluginContext_nativeCoverApp(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeOverlays().coverApp(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimePluginContext_nativeUncoverApp(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeOverlays().uncoverApp(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeCutouts(JNIEnv* env, jclass, jintArray edges) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setCutouts(haylen::platform::android::Jni::toInts(*env, edges)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeSafeArea(JNIEnv*, jclass, jint left, jint top, jint right, jint bottom, jint statusBar) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setSafeArea({.left = static_cast<float>(left), .top = static_cast<float>(top), .right = static_cast<float>(right), .bottom = static_cast<float>(bottom)}, static_cast<float>(statusBar)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeTelevision(JNIEnv*, jclass, jboolean television) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setTelevision(television == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAmbient_nativeChanged(JNIEnv*, jclass, jboolean active, jboolean lowBit, jboolean burnInProtection) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Runtime>().changeAmbient({.active = active == JNI_TRUE, .lowBit = lowBit == JNI_TRUE, .burnInProtection = burnInProtection == JNI_TRUE}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAmbient_nativeUpdate(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Runtime>().updateAmbient(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenMainThread_nativeRun(JNIEnv*, jclass, jlong work) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::MainThread::run(work); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeScreenRound(JNIEnv*, jclass, jboolean round) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setScreenRound(round == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeLink(JNIEnv* env, jclass, jbyteArray url) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLink(haylen::platform::android::Jni::toString(*env, url)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDroppedFiles_nativeDrop(JNIEnv* env, jclass, jobjectArray paths, jfloat x, jfloat y) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Activity::receiveFileDrop(haylen::platform::android::Jni::toStrings(*env, paths), {x, y}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeTouchpadScroll(JNIEnv*, jclass, jint phase, jfloat x, jfloat y, jfloat deltaX, jfloat deltaY, jlong nanoseconds) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::MouseWheel::receiveTouchpadScroll(phase, x, y, deltaX, deltaY, nanoseconds); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeLowMemory(JNIEnv*, jclass, jboolean critical) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportMemoryWarning(critical == JNI_TRUE ? haylen::platform::Event::MemoryLevel::Critical : haylen::platform::Event::MemoryLevel::Warning); });
}

JNIEXPORT jfloat JNICALL Java_dev_haylen_HaylenSplash_nativeFadeOut(JNIEnv*, jclass) {
    return haylen::platform::BoundaryGuard::run(__func__, 0.0F, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().getSplashFadeOut(); });
}

JNIEXPORT jboolean JNICALL Java_dev_haylen_HaylenSplash_nativeFramePresented(JNIEnv*, jclass) {
    return haylen::platform::BoundaryGuard::run(__func__, JNI_FALSE, [&] { return static_cast<jboolean>(haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().isFramePresented()); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeKeyboard(JNIEnv*, jclass, jint x, jint y, jint width, jint height) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::TextInput::receiveKeyboard(x, y, width, height); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeDensity(JNIEnv*, jclass, jfloat density) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setDensity(density); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeOrientation(JNIEnv*, jclass, jboolean portrait) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setOrientation(portrait == JNI_TRUE ? haylen::platform::Orientation::Portrait : haylen::platform::Orientation::Landscape); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPointer_nativeMove(JNIEnv*, jclass, jfloat x, jfloat y, jfloat deltaX, jfloat deltaY, jboolean raw) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Pointer::receiveMove({x, y}, {deltaX, deltaY}, raw == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPointer_nativeButton(JNIEnv*, jclass, jint button, jboolean pressed, jfloat x, jfloat y) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Pointer::receiveButton(button, pressed == JNI_TRUE, {x, y}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPointer_nativeScroll(JNIEnv*, jclass, jfloat x, jfloat y, jfloat stepsX, jfloat stepsY) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Pointer::receiveScroll({x, y}, {stepsX, stepsY}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenTurnScreen_nativeWindowShape(JNIEnv*, jclass, jboolean free, jboolean filling) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().setWindowShape(free == JNI_TRUE, filling == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEditText_nativeTextEdited(JNIEnv* env, jclass, jlong field, jlong revision, jbyteArray text, jint selectionStart, jint selectionEnd, jint compositionStart, jint compositionEnd) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::TextInput::receiveEdit(*env, field, revision, text, selectionStart, selectionEnd, compositionStart, compositionEnd); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEditText_nativeTextAction(JNIEnv*, jclass, jlong field, jint action) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::TextInput::receiveAction(field, action); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEditMenu_nativeTextCommand(JNIEnv*, jclass, jlong field, jint command) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::TextInput::receiveCommand(field, command); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAutofill_nativeTextAutofilled(JNIEnv* env, jclass, jlong field, jbyteArray text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::TextInput::receiveAutofill(*env, field, text); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAudioSession_nativeInterruption(JNIEnv*, jclass, jboolean began) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Player::postEvent({.type = began == JNI_TRUE ? haylen::platform::Event::Type::InterruptionBegan : haylen::platform::Event::Type::InterruptionEnded}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenNetwork_nativeNetwork(JNIEnv*, jclass, jboolean online) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Player::postEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = online == JNI_TRUE}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeControllerAdded(JNIEnv* env, jclass, jint device, jbyteArray name, jint vendor, jint product, jint keys, jfloatArray axes, jboolean analogTriggers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Gamepads>().add(device, haylen::platform::android::Jni::toString(*env, name), haylen::platform::android::Gamepads::describe(vendor, product, keys, haylen::platform::android::Jni::toFloats(*env, axes)), analogTriggers == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeControllerRefused(JNIEnv*, jclass, jint device) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Gamepads>().refuse(device); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeControllerRemoved(JNIEnv*, jclass, jint device) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Gamepads>().remove(device); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeBack(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Keys::receiveBack(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeBackKey(JNIEnv*, jclass, jboolean down) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Keys::receiveBackKey(down == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenSystemState_nativeTheme(JNIEnv*, jclass, jboolean dark) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportTheme(dark == JNI_TRUE ? haylen::platform::Theme::Dark : haylen::platform::Theme::Light); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenSystemState_nativeLanguages(JNIEnv* env, jclass, jbyteArray languages) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLanguages(haylen::platform::android::DeviceInfo::toLanguages(haylen::platform::android::Jni::toString(*env, languages))); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibility_nativeAccessibility(JNIEnv* env, jclass, jfloatArray textSizes, jboolean reducedMotion, jboolean highContrast, jboolean screenReader, jfloat doubleTapInterval, jfloat longPressDuration) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilitySettings(haylen::platform::android::Accessibility::toSettings(haylen::platform::android::Jni::toFloats(*env, textSizes), reducedMotion == JNI_TRUE, highContrast == JNI_TRUE, screenReader == JNI_TRUE, doubleTapInterval, longPressDuration)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibilityTree_nativeWanted(JNIEnv*, jclass, jboolean wanted) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::AccessibilityTree>().setWanted(wanted == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibilityTree_nativeOutputsWanted(JNIEnv*, jclass, jboolean wanted) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::AccessibilityTree>().setOutputsWanted(wanted == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibilityTree_nativePerform(JNIEnv* env, jclass, jlong element, jint action, jint selectionStart, jint selectionEnd, jbyteArray text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = static_cast<std::uint64_t>(element), .action = static_cast<haylen::platform::AccessibilityElement::Action>(action), .selectionStart = static_cast<std::uint32_t>(selectionStart), .selectionEnd = static_cast<std::uint32_t>(selectionEnd), .text = text == nullptr ? std::string() : haylen::platform::android::Jni::toString(*env, text)}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplays_nativeDisplays(JNIEnv* env, jclass, jbyteArray json, jint windowDisplay) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Displays>().receive(haylen::platform::android::Jni::toString(*env, json), windowDisplay); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOutputs_nativeSurface(JNIEnv* env, jclass, jint number, jobject surface, jint width, jint height, jfloat density) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Outputs>().receiveSurface(*env, static_cast<std::uint32_t>(number), surface, width, height, density); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOutputs_nativeEnded(JNIEnv* env, jclass, jint number, jint ending, jbyteArray reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Outputs>().receiveEnding(static_cast<std::uint32_t>(number), static_cast<haylen::platform::Output::Ending>(ending), haylen::platform::android::Jni::toString(*env, reason)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOutputs_nativeTouch(JNIEnv* env, jclass, jint number, jint type, jintArray ids, jfloatArray points, jint changed) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Outputs>().receiveTouch(*env, static_cast<std::uint32_t>(number), type, ids, points, changed); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenNativeViews_nativeEvent(JNIEnv* env, jclass, jlong id, jint kind, jfloat width, jfloat height, jbyteArray name, jbyteArray data, jbyteArray code, jbyteArray message) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::NativeViews>().receiveEvent(*env, static_cast<std::uint64_t>(id), static_cast<haylen::platform::NativeViewsClient::EventKind>(kind), width, height, name, data, code, message); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenNativeViews_nativeOverlaySurface(JNIEnv* env, jclass, jobject surface) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::NativeViews>().receiveOverlaySurface(*env, surface); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenFold_nativeFold(JNIEnv*, jclass, jboolean present, jint left, jint top, jint right, jint bottom, jboolean vertical, jboolean halfOpened, jboolean separating, jboolean occluding) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Activity>().receiveFold({.present = present == JNI_TRUE, .left = left, .top = top, .right = right, .bottom = bottom, .vertical = vertical == JNI_TRUE, .halfOpened = halfOpened == JNI_TRUE, .separating = separating == JNI_TRUE, .occluding = occluding == JNI_TRUE}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBattery_nativeBattery(JNIEnv*, jclass, jboolean present, jint level, jint scale, jint status) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportBattery(haylen::platform::android::BatteryStatus::toBattery(present == JNI_TRUE, level, scale, status)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPowerSaving_nativePowerSaving(JNIEnv*, jclass, jboolean enabled) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportPowerSaving(enabled == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenThermalState_nativeThermalState(JNIEnv*, jclass, jint status) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportThermalState(haylen::platform::android::ThermalStatus::toThermalState(status)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenTimeZone_nativeTimeZone(JNIEnv* env, jclass, jbyteArray zone) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportTimeZone(haylen::platform::android::Jni::toString(*env, zone)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeScreen_nativeFinish(JNIEnv* env, jclass, jlong id, jboolean ok, jbyteArray json, jobjectArray buffers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(static_cast<std::uint64_t>(id), ok == JNI_TRUE, haylen::platform::android::Jni::toString(*env, json), haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Jni>().toBuffers(*env, buffers)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeScreen_nativeRestore(JNIEnv* env, jclass, jbyteArray plugin, jbyteArray name, jbyteArray state, jboolean ok, jbyteArray json, jobjectArray buffers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().restore(haylen::platform::android::Jni::toString(*env, plugin), haylen::platform::android::Jni::toString(*env, name), haylen::platform::android::Jni::toString(*env, state), ok == JNI_TRUE, haylen::platform::android::Jni::toString(*env, json), haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Jni>().toBuffers(*env, buffers)); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenRuntimeVideoStream_nativeOpen(JNIEnv* env, jclass, jbyteArray plugin, jbyteArray name, jint format, jint width, jint height) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::android::Streams::openVideo(*env, plugin, name, format, width, height); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeVideoStream_nativePushBuffer(JNIEnv* env, jclass, jlong stream, jobject pixels, jint offset, jint length, jint width, jint height, jint stride, jdouble timestamp) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Streams::pushVideoBuffer(*env, stream, pixels, offset, length, width, height, stride, timestamp); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeVideoStream_nativePushArray(JNIEnv* env, jclass, jlong stream, jbyteArray pixels, jint offset, jint length, jint width, jint height, jint stride, jdouble timestamp) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Streams::pushVideoArray(*env, stream, pixels, offset, length, width, height, stride, timestamp); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeVideoStream_nativePushBitmap(JNIEnv* env, jclass, jlong stream, jobject bitmap, jdouble timestamp) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Streams::pushBitmap(*env, stream, bitmap, timestamp); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeVideoStream_nativePushHardwareBuffer(JNIEnv* env, jclass, jlong stream, jobject buffer, jint fence, jint dataSpace, jdouble timestamp, jobject released) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Streams::pushHardwareBuffer(*env, stream, buffer, fence, dataSpace, timestamp, released, haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::FrameReleases>()); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenRuntimeAudioStream_nativeOpen(JNIEnv* env, jclass, jbyteArray plugin, jbyteArray name, jint sampleRate, jint channels, jint format, jint capacity) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::android::Streams::openAudio(*env, plugin, name, sampleRate, channels, format, capacity); });
}

JNIEXPORT jint JNICALL Java_dev_haylen_HaylenRuntimeAudioStream_nativePushFloats(JNIEnv* env, jclass, jlong stream, jfloatArray samples, jint frames) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::android::Streams::pushFloats(*env, stream, samples, frames); });
}

JNIEXPORT jint JNICALL Java_dev_haylen_HaylenRuntimeAudioStream_nativePushShorts(JNIEnv* env, jclass, jlong stream, jshortArray samples, jint frames) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::android::Streams::pushShorts(*env, stream, samples, frames); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEngine_nativeContext(JNIEnv* env, jclass, jobject assets, jbyteArray filesFolder) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::Context>().set(*env, assets, haylen::platform::android::Jni::toString(*env, filesFolder)); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenRuntimeEngineHold_nativeHold(JNIEnv* env, jclass, jbyteArray reason) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::android::Runtime::hold(haylen::platform::android::Jni::toString(*env, reason)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeEngineHold_nativeRelease(JNIEnv*, jclass, jlong handle) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::Runtime::release(handle); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenRuntimeBackgroundTask_nativeStart(JNIEnv* env, jclass, jbyteArray name, jfloat seconds) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginBackgroundTasks>().start(haylen::platform::android::Jni::toString(*env, name), seconds); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeBackgroundTask_nativeEnd(JNIEnv*, jclass, jlong handle) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::android::PluginBackgroundTasks::end(handle); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeAdd(JNIEnv* env, jclass, jbyteArray id, jbyteArray plugin, jbyteArray title, jobject surface, jint width, jint height, jfloat density) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().add(*env, haylen::platform::android::Jni::toString(*env, id), haylen::platform::android::Jni::toString(*env, plugin), haylen::platform::android::Jni::toString(*env, title), surface, width, height, density); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeWorkArea(JNIEnv* env, jclass, jbyteArray id, jint left, jint top, jint width, jint height) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().setWorkArea(haylen::platform::android::Jni::toString(*env, id), {static_cast<float>(left), static_cast<float>(top), static_cast<float>(width), static_cast<float>(height)}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeAppearance(JNIEnv* env, jclass, jbyteArray id, jint appearance) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().setAppearance(haylen::platform::android::Jni::toString(*env, id), appearance); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeForeground(JNIEnv* env, jclass, jbyteArray id, jboolean foreground) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().setForeground(haylen::platform::android::Jni::toString(*env, id), foreground == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeScroll(JNIEnv* env, jclass, jbyteArray id, jfloat x, jfloat y, jint phase) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().postScroll(haylen::platform::android::Jni::toString(*env, id), x, y, phase); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeKey(JNIEnv* env, jclass, jbyteArray id, jbyteArray key, jboolean pressed) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().postKey(haylen::platform::android::Jni::toString(*env, id), haylen::platform::android::Jni::toString(*env, key), pressed == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenRuntimeDisplay_nativeRemove(JNIEnv* env, jclass, jbyteArray id) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::android::PluginDisplays>().remove(haylen::platform::android::Jni::toString(*env, id)); });
}
}
