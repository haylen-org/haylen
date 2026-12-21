// The JNI entry points of the runtime: `JNI_OnLoad` and the native methods of the Java classes of the `haylen` Android library, which the virtual machine looks up by their JNI names in the exports of the library, so they hold no class and each one forwards to a class through the guard of the entries from other languages. No C++ code calls them, so they all live in this file, and every library that links the runtime takes its `JNI_OnLoad`, which keeps the whole file in the library.
#include <jni.h>

#include <cstdint>
#include <string>

#include "haylen/platform/Event.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/BridgeRelay.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"
#include "platform/ScreenRelay.hpp"
#include "platform/android/AndroidAccessibility.hpp"
#include "platform/android/AndroidAccessibilityTree.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidBackgroundTime.hpp"
#include "platform/android/AndroidBatteryStatus.hpp"
#include "platform/android/AndroidContext.hpp"
#include "platform/android/AndroidDeviceInfo.hpp"
#include "platform/android/AndroidDisplays.hpp"
#include "platform/android/AndroidGamepads.hpp"
#include "platform/android/AndroidJni.hpp"
#include "platform/android/AndroidKeys.hpp"
#include "platform/android/AndroidMouseWheel.hpp"
#include "platform/android/AndroidOutputs.hpp"
#include "platform/android/AndroidPluginDisplays.hpp"
#include "platform/android/AndroidPointer.hpp"
#include "platform/android/AndroidRuntime.hpp"
#include "platform/android/AndroidStreams.hpp"
#include "platform/android/AndroidTextInput.hpp"
#include "platform/android/AndroidThermalStatus.hpp"

extern "C" {

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    return haylen::platform::BoundaryGuard::run(__func__, JNI_ERR, [&] { return haylen::platform::AndroidRuntime::load(*vm); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBridge_nativeResolve(JNIEnv* env, jclass, jlong call, jboolean ok, jbyteArray result, jobjectArray buffers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getBridgeRelay().resolve(static_cast<std::uint64_t>(call), ok == JNI_TRUE, haylen::platform::AndroidJni::toString(*env, result), haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidJni>().toBuffers(*env, buffers)); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenPayload_nativeShare(JNIEnv*, jclass, jlong handle) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::AndroidJni::shareView(handle); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBridge_nativeEmit(JNIEnv* env, jclass, jbyteArray event, jbyteArray payload, jobjectArray buffers, jboolean retain, jboolean batched) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getBridgeRelay().emitOrKeep({.name = haylen::platform::AndroidJni::toString(*env, event), .json = haylen::platform::AndroidJni::toString(*env, payload), .buffers = haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidJni>().toBuffers(*env, buffers), .options = {.retain = retain == JNI_TRUE, .batched = batched == JNI_TRUE}}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBackgroundHolds_nativeExpired(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidBackgroundTime>().expire(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOverlayLayer_nativeReserveInsets(JNIEnv* env, jclass, jbyteArray key, jint left, jint top, jint right, jint bottom) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeViews().reserveInsets(haylen::platform::AndroidJni::toString(*env, key), {.left = static_cast<float>(left), .top = static_cast<float>(top), .right = static_cast<float>(right), .bottom = static_cast<float>(bottom)}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOverlayLayer_nativeReleaseInsets(JNIEnv* env, jclass, jbyteArray key) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeViews().releaseInsets(haylen::platform::AndroidJni::toString(*env, key)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPluginContext_nativeCoverApp(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeViews().coverApp(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPluginContext_nativeUncoverApp(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeViews().uncoverApp(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeCutouts(JNIEnv* env, jclass, jintArray edges) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().setCutouts(haylen::platform::AndroidJni::toInts(*env, edges)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeSafeArea(JNIEnv*, jclass, jint left, jint top, jint right, jint bottom, jint statusBar) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().setSafeArea({.left = static_cast<float>(left), .top = static_cast<float>(top), .right = static_cast<float>(right), .bottom = static_cast<float>(bottom)}, static_cast<float>(statusBar)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeTelevision(JNIEnv*, jclass, jboolean television) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().setTelevision(television == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeLink(JNIEnv* env, jclass, jbyteArray url) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLink(haylen::platform::AndroidJni::toString(*env, url)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeTouchpadScroll(JNIEnv*, jclass, jint phase, jfloat x, jfloat y, jfloat deltaX, jfloat deltaY) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidMouseWheel::receiveTouchpadScroll(phase, x, y, deltaX, deltaY); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeLowMemory(JNIEnv*, jclass, jboolean critical) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportMemoryWarning(critical == JNI_TRUE ? haylen::platform::Event::MemoryLevel::Critical : haylen::platform::Event::MemoryLevel::Warning); });
}

JNIEXPORT jfloat JNICALL Java_dev_haylen_HaylenSplash_nativeFadeOut(JNIEnv*, jclass) {
    return haylen::platform::BoundaryGuard::run(__func__, 0.0F, [&] { return haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().getSplashFadeOut(); });
}

JNIEXPORT jboolean JNICALL Java_dev_haylen_HaylenSplash_nativeFramePresented(JNIEnv*, jclass) {
    return haylen::platform::BoundaryGuard::run(__func__, JNI_FALSE, [&] { return static_cast<jboolean>(haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().isFramePresented()); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeKeyboard(JNIEnv*, jclass, jint x, jint y, jint width, jint height) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidTextInput::receiveKeyboard(x, y, width, height); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeDensity(JNIEnv*, jclass, jfloat density) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().setDensity(density); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeOrientation(JNIEnv*, jclass, jboolean portrait) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().setOrientation(portrait == JNI_TRUE ? haylen::platform::Orientation::Portrait : haylen::platform::Orientation::Landscape); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPointer_nativeMove(JNIEnv*, jclass, jfloat x, jfloat y, jfloat deltaX, jfloat deltaY) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidPointer::receiveMove({x, y}, {deltaX, deltaY}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPointer_nativeButton(JNIEnv*, jclass, jint button, jboolean pressed, jfloat x, jfloat y) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidPointer::receiveButton(button, pressed == JNI_TRUE, {x, y}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPointer_nativeScroll(JNIEnv*, jclass, jfloat x, jfloat y, jfloat stepsX, jfloat stepsY) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidPointer::receiveScroll({x, y}, {stepsX, stepsY}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenTurnScreen_nativeWindowShape(JNIEnv*, jclass, jboolean free, jboolean filling) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().setWindowShape(free == JNI_TRUE, filling == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEditText_nativeTextEdited(JNIEnv* env, jclass, jlong field, jlong revision, jbyteArray text, jint selectionStart, jint selectionEnd, jint compositionStart, jint compositionEnd) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidTextInput::receiveEdit(*env, field, revision, text, selectionStart, selectionEnd, compositionStart, compositionEnd); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEditText_nativeTextAction(JNIEnv*, jclass, jlong field, jint action) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidTextInput::receiveAction(field, action); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEditMenu_nativeTextCommand(JNIEnv*, jclass, jlong field, jint command) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidTextInput::receiveCommand(field, command); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAutofill_nativeTextAutofilled(JNIEnv* env, jclass, jlong field, jbyteArray text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidTextInput::receiveAutofill(*env, field, text); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAudioFocus_nativeInterruption(JNIEnv*, jclass, jboolean began) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Player::postEvent({.type = began == JNI_TRUE ? haylen::platform::Event::Type::InterruptionBegan : haylen::platform::Event::Type::InterruptionEnded}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenNetwork_nativeNetwork(JNIEnv*, jclass, jboolean online) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Player::postEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = online == JNI_TRUE}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeControllerAdded(JNIEnv* env, jclass, jint device, jbyteArray name, jint vendor) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidGamepads>().add(device, haylen::platform::AndroidJni::toString(*env, name), static_cast<std::uint16_t>(vendor)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeControllerRemoved(JNIEnv*, jclass, jint device) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidGamepads>().remove(device); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeBack(JNIEnv*, jclass) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidKeys::receiveBack(); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenActivity_nativeBackKey(JNIEnv*, jclass, jboolean down) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidKeys::receiveBackKey(down == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenSystemState_nativeTheme(JNIEnv*, jclass, jboolean dark) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportTheme(dark == JNI_TRUE ? haylen::platform::Theme::Dark : haylen::platform::Theme::Light); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenSystemState_nativeLanguages(JNIEnv* env, jclass, jbyteArray languages) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportLanguages(haylen::platform::AndroidDeviceInfo::toLanguages(haylen::platform::AndroidJni::toString(*env, languages))); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibility_nativeAccessibility(JNIEnv* env, jclass, jfloatArray textSizes, jboolean reducedMotion, jboolean highContrast, jboolean screenReader) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilitySettings(haylen::platform::AndroidAccessibility::toSettings(haylen::platform::AndroidJni::toFloats(*env, textSizes), reducedMotion == JNI_TRUE, highContrast == JNI_TRUE, screenReader == JNI_TRUE)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibilityTree_nativeWanted(JNIEnv*, jclass, jboolean wanted) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidAccessibilityTree>().setWanted(wanted == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenAccessibilityTree_nativePerform(JNIEnv* env, jclass, jlong element, jint action, jint selectionStart, jint selectionEnd, jbyteArray text) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportAccessibilityAction({.element = static_cast<std::uint64_t>(element), .action = static_cast<haylen::platform::AccessibilityElement::Action>(action), .selectionStart = static_cast<std::uint32_t>(selectionStart), .selectionEnd = static_cast<std::uint32_t>(selectionEnd), .text = text == nullptr ? std::string() : haylen::platform::AndroidJni::toString(*env, text)}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplays_nativeDisplays(JNIEnv* env, jclass, jbyteArray json, jint windowDisplay) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidDisplays>().receive(haylen::platform::AndroidJni::toString(*env, json), windowDisplay); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOutputs_nativeSurface(JNIEnv* env, jclass, jint number, jobject surface, jint width, jint height, jfloat density) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidOutputs>().receiveSurface(*env, static_cast<std::uint32_t>(number), surface, width, height, density); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOutputs_nativeEnded(JNIEnv* env, jclass, jint number, jint ending, jbyteArray reason) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidOutputs>().receiveEnding(static_cast<std::uint32_t>(number), static_cast<haylen::platform::Output::Ending>(ending), haylen::platform::AndroidJni::toString(*env, reason)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenOutputs_nativeTouch(JNIEnv* env, jclass, jint number, jint type, jintArray ids, jfloatArray points, jint changed) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidOutputs>().receiveTouch(*env, static_cast<std::uint32_t>(number), type, ids, points, changed); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenFold_nativeFold(JNIEnv*, jclass, jboolean present, jint left, jint top, jint right, jint bottom, jboolean vertical, jboolean halfOpened, jboolean separating, jboolean occluding) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidActivity>().receiveFold({.present = present == JNI_TRUE, .left = left, .top = top, .right = right, .bottom = bottom, .vertical = vertical == JNI_TRUE, .halfOpened = halfOpened == JNI_TRUE, .separating = separating == JNI_TRUE, .occluding = occluding == JNI_TRUE}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenBattery_nativeBattery(JNIEnv*, jclass, jboolean present, jint level, jint scale, jint status) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportBattery(haylen::platform::AndroidBatteryStatus::toBattery(present == JNI_TRUE, level, scale, status)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenPowerSaving_nativePowerSaving(JNIEnv*, jclass, jboolean enabled) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportPowerSaving(enabled == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenThermalState_nativeThermalState(JNIEnv*, jclass, jint status) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportThermalState(haylen::platform::AndroidThermalStatus::toThermalState(status)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenTimeZone_nativeTimeZone(JNIEnv* env, jclass, jbyteArray zone) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getSystemState().reportTimeZone(haylen::platform::AndroidJni::toString(*env, zone)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenScreen_nativeFinish(JNIEnv* env, jclass, jlong id, jboolean ok, jbyteArray json, jobjectArray buffers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().finish(static_cast<std::uint64_t>(id), ok == JNI_TRUE, haylen::platform::AndroidJni::toString(*env, json), haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidJni>().toBuffers(*env, buffers)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenScreen_nativeRestore(JNIEnv* env, jclass, jbyteArray plugin, jbyteArray name, jbyteArray state, jboolean ok, jbyteArray json, jobjectArray buffers) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getNativeReplies().getScreenRelay().restore(haylen::platform::AndroidJni::toString(*env, plugin), haylen::platform::AndroidJni::toString(*env, name), haylen::platform::AndroidJni::toString(*env, state), ok == JNI_TRUE, haylen::platform::AndroidJni::toString(*env, json), haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidJni>().toBuffers(*env, buffers)); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenVideoStream_nativeOpen(JNIEnv* env, jclass, jbyteArray plugin, jbyteArray name, jint format, jint width, jint height) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::AndroidStreams::openVideo(*env, plugin, name, format, width, height); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenVideoStream_nativePushBuffer(JNIEnv* env, jclass, jlong stream, jobject pixels, jint offset, jint length, jint width, jint height, jint stride, jdouble timestamp) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidStreams::pushVideoBuffer(*env, stream, pixels, offset, length, width, height, stride, timestamp); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenVideoStream_nativePushArray(JNIEnv* env, jclass, jlong stream, jbyteArray pixels, jint offset, jint length, jint width, jint height, jint stride, jdouble timestamp) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidStreams::pushVideoArray(*env, stream, pixels, offset, length, width, height, stride, timestamp); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenVideoStream_nativePushBitmap(JNIEnv* env, jclass, jlong stream, jobject bitmap, jdouble timestamp) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidStreams::pushBitmap(*env, stream, bitmap, timestamp); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenAudioStream_nativeOpen(JNIEnv* env, jclass, jbyteArray plugin, jbyteArray name, jint sampleRate, jint channels, jint format, jint capacity) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::AndroidStreams::openAudio(*env, plugin, name, sampleRate, channels, format, capacity); });
}

JNIEXPORT jint JNICALL Java_dev_haylen_HaylenAudioStream_nativePushFloats(JNIEnv* env, jclass, jlong stream, jfloatArray samples, jint frames) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::AndroidStreams::pushFloats(*env, stream, samples, frames); });
}

JNIEXPORT jint JNICALL Java_dev_haylen_HaylenAudioStream_nativePushShorts(JNIEnv* env, jclass, jlong stream, jshortArray samples, jint frames) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::AndroidStreams::pushShorts(*env, stream, samples, frames); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEngine_nativeContext(JNIEnv* env, jclass, jobject assets, jbyteArray filesFolder) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidContext>().set(*env, assets, haylen::platform::AndroidJni::toString(*env, filesFolder)); });
}

JNIEXPORT jlong JNICALL Java_dev_haylen_HaylenEngine_nativeHold(JNIEnv* env, jclass, jbyteArray reason) {
    return haylen::platform::BoundaryGuard::run(__func__, 0, [&] { return haylen::platform::AndroidRuntime::hold(haylen::platform::AndroidJni::toString(*env, reason)); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenEngineHold_nativeRelease(JNIEnv*, jclass, jlong handle) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::AndroidRuntime::release(handle); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeAdd(JNIEnv* env, jclass, jbyteArray id, jbyteArray plugin, jbyteArray title, jobject surface, jint width, jint height, jfloat density) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().add(*env, haylen::platform::AndroidJni::toString(*env, id), haylen::platform::AndroidJni::toString(*env, plugin), haylen::platform::AndroidJni::toString(*env, title), surface, width, height, density); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeWorkArea(JNIEnv* env, jclass, jbyteArray id, jint left, jint top, jint width, jint height) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().setWorkArea(haylen::platform::AndroidJni::toString(*env, id), {static_cast<float>(left), static_cast<float>(top), static_cast<float>(width), static_cast<float>(height)}); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeAppearance(JNIEnv* env, jclass, jbyteArray id, jint appearance) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().setAppearance(haylen::platform::AndroidJni::toString(*env, id), appearance); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeForeground(JNIEnv* env, jclass, jbyteArray id, jboolean foreground) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().setForeground(haylen::platform::AndroidJni::toString(*env, id), foreground == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeScroll(JNIEnv* env, jclass, jbyteArray id, jfloat x, jfloat y, jint phase) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().postScroll(haylen::platform::AndroidJni::toString(*env, id), x, y, phase); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeKey(JNIEnv* env, jclass, jbyteArray id, jbyteArray key, jboolean pressed) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().postKey(haylen::platform::AndroidJni::toString(*env, id), haylen::platform::AndroidJni::toString(*env, key), pressed == JNI_TRUE); });
}

JNIEXPORT void JNICALL Java_dev_haylen_HaylenDisplay_nativeRemove(JNIEnv* env, jclass, jbyteArray id) {
    haylen::platform::BoundaryGuard::run(__func__, [&] { haylen::platform::Process::getCurrent().getCapabilities().get<haylen::platform::AndroidPluginDisplays>().remove(haylen::platform::AndroidJni::toString(*env, id)); });
}
}
