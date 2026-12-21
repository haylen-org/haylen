#pragma once

#include <jni.h>
#include <pthread.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/platform/ScreenRequest.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "platform/android/JavaLocalRef.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// Calls into the Java side of the `haylen` Android library: the platform bridge of `dev.haylen.HaylenBridge`, the plugins of `dev.haylen.HaylenPlugins`, the text input of `dev.haylen.HaylenTextInput`, the orientation lock, the back callback and the system services of `dev.haylen.HaylenActivity`, the screens of plugins of `dev.haylen.HaylenScreens`, the elements that screen readers read of `dev.haylen.HaylenAccessibilityTree` and whether the app may reach the local network of `dev.haylen.HaylenNetwork`. A native thread attaches to the Java VM the first time it calls Java and detaches when it ends. An exception that a Java method throws never stays pending: it is logged with its stack and cleared, and a call that expects an answer gets a failed one.
class JavaBridge final {
  public:
    // Resolves the Java classes the native side calls, including the HTTP transport of Varn, which `JNI_OnLoad` does because the app class loader is still in reach there, reads the plugins that the process loaded before and hands the bridge relay the events that Java kept until the library loaded. Returns the JNI version, or `JNI_ERR` when the APK lacks a class.
    static jint load(JavaVM* vm);

    // Hands a call to the Java handler registry with the byte buffers of its parameters as byte arrays, and the registry answers through the bridge relay.
    static void dispatch(std::uint64_t id, std::string_view method, std::string_view paramsJson, std::span<const std::vector<std::byte>> buffers, std::span<const varn::dataview::DataView> views);

    // Tells the Java handler of a call that the app gave it up.
    static void cancel(std::uint64_t id);

    // Hands the JSON report of the error that stopped the app to the plugins.
    static void reportError(std::string_view reportJson);

    // The ids of the plugins whose native part the process loaded.
    [[nodiscard]] static const std::vector<std::string>& getPlugins() noexcept;

    // Hands a text field as JSON to the hidden text field, or lets it go, from the frame thread.
    static void editText(std::string_view fieldJson);
    static void finishText();

    // Hands the text fields on the screen as a JSON list to the autofill service of the system, and tells it that the person sent a form.
    static void setVisibleTextFields(std::string_view fieldsJson);
    static void submitForm();

    // Shows the floating edit menu of the system with the field, the target and the commands as JSON, or hides it.
    static void showEditMenu(std::string_view menuJson);
    static void hideEditMenu();

    // Takes 0 for landscape, 1 for portrait and 2 for any orientation.
    static void lockOrientation(int value);

    // Covers the activity with the turn screen, with 0 for landscape or 1 for portrait and the colors of its background and text in light and dark mode as ARGB, or removes it.
    static void showTurnScreen(int orientation, const std::array<std::int32_t, 4>& colors);
    static void hideTurnScreen();

    // Takes the value of `Window::StatusBar`: 0 hides the status bar, and 1, 2 and 3 show it with the content of the theme of the system, light content or dark content.
    static void setStatusBar(int value);

    // Takes the value of `Window::SystemGestures`: 0 shows the navigation bar and leaves the gestures to the system, 1 hides the navigation bar and keeps the back gesture off the lower part of the side edges, and 2 hides the navigation bar.
    static void setSystemGestures(int value);

    // Keeps the screen of the device on while the activity shows, or leaves it to the system.
    static void keepScreenOn(bool value);

    // Tells the activity whether the app takes the back button, which on Android 13 and later decides whether back reaches the app or leaves it with the back animation of the system.
    static void captureBack(bool value);

    // What Android tells about the device, as the JSON that `AndroidDeviceInfo` reads.
    [[nodiscard]] static std::string getSystemInfo();

    // The sentence that engine-owned network errors end with while the app does not declare the permission `INTERNET`, or an empty text.
    [[nodiscard]] static std::string getNetworkRequirement();

    // The WebSocket address of the development server that the intent of a debuggable app names, which `haylen app run` launches it with, or an empty text.
    [[nodiscard]] static std::string getDevelopmentServer();

    // The launch arguments of the app that the intent of the activity holds in the extra `dev.haylen.arguments`, such as the test that a UI test opens.
    [[nodiscard]] static std::vector<std::string> getLaunchArguments();

    // Whether Android lets the app reach the local network now, from any thread and without a prompt, for the failures that explain why it blocked a request, which an app that targets Android 17 reaches only with the permission `ACCESS_LOCAL_NETWORK`.
    [[nodiscard]] static bool isLocalNetworkAllowed();

    // Whether the system destroys the activity only to make it again at once, such as for a new configuration.
    [[nodiscard]] static bool isRelaunching(jobject activity);

    // Whether the merged manifest of the app declares a service of the type `mediaPlayback`, which lets it play audio in the background.
    [[nodiscard]] static bool isBackgroundAudioDeclared();

    // Tells the activity whether the app plays audio in the background, which keeps the audio focus there.
    static void setBackgroundAudio(bool value);

    // Asks Android for time in the background while the holds of the engine last, and answers whether it gives it. The end lets that time go, from any thread.
    [[nodiscard]] static bool beginBackgroundHolds();
    static void endBackgroundHolds();
    static void rumbleGamepad(std::int32_t device, float low, float high, std::int64_t milliseconds);

    // The clipboard of the system, which the frame thread reads and writes. A write answers unsupported while no activity exists or when Java fails.
    [[nodiscard]] static SystemAnswer setClipboard(std::string_view text);
    [[nodiscard]] static std::string getClipboard();

    // Shows an output in a presentation on the display of the number that the display manager gives, or dismisses it, through `HaylenOutputs`. A presentation that Java never took ends its output.
    static void openOutput(std::uint32_t number, std::string_view display, std::string_view title);
    static void closeOutput(std::uint32_t number);

    // Hands what an update changed in the tree of accessible elements, as the JSON of `AccessibilityElements::write`, and the announcements of the app to the screen readers of the activity. The Java side tells whether it wants the tree, which the frame thread reads.
    static void updateAccessibility(std::span<const std::byte> records);
    static void announce(std::string_view text, bool interrupt);
    static void setAccessibilityWanted(bool value) noexcept {
        accessibilityWanted.store(value, std::memory_order_relaxed);
    }
    [[nodiscard]] static bool isAccessibilityWanted() noexcept {
        return accessibilityWanted.load(std::memory_order_relaxed);
    }

    // Opens the screen of a plugin, and the Java side ends it through the screen relay. A screen that Java never took fails at once.
    static void openScreen(const ScreenRequest& request);
    static void cancelScreen(std::uint64_t id);

    // Text crosses JNI as UTF-8 bytes, because the JNI string functions use a modified UTF-8 that breaks characters outside the Basic Multilingual Plane, such as emoji.
    [[nodiscard]] static std::string toString(JNIEnv& env, jbyteArray bytes);

    // Copy an array of integers or of floats that Java hands over.
    [[nodiscard]] static std::vector<std::int32_t> toInts(JNIEnv& env, jintArray values);
    [[nodiscard]] static std::vector<float> toFloats(JNIEnv& env, jfloatArray values);

    // Reads an array of texts that Java hands over as UTF-8 byte arrays.
    [[nodiscard]] static std::vector<std::string> toStrings(JNIEnv& env, jobjectArray texts);

    // Copies the buffers that Java hands over, each a byte array or a direct `ByteBuffer`, once.
    [[nodiscard]] static std::vector<std::vector<std::byte>> toBuffers(JNIEnv& env, jobjectArray buffers);

    // Takes another reference to the view of a handle that the engine lends to Java, and hands it to Java.
    [[nodiscard]] static jlong shareView(jlong handle) noexcept;

  private:
    [[nodiscard]] static JNIEnv& getEnv();
    static void detachThread(void* env);

    [[nodiscard]] static JavaLocalRef<jbyteArray> toBytes(JNIEnv& env, std::string_view text);
    [[nodiscard]] static JavaLocalRef<jobjectArray> toByteArrays(JNIEnv& env, std::span<const std::vector<std::byte>> buffers);

    // Lends Java the handle of each view, which stays alive until the call into Java returns, so Java takes references of its own through `shareView`.
    [[nodiscard]] static JavaLocalRef<jlongArray> toViewHandles(JNIEnv& env, std::span<const varn::dataview::DataView> views);

    // Returns the text of a byte array that a static method of Java returns, or `fallback` when the method threw.
    [[nodiscard]] static std::string callText(JNIEnv& env, jclass owner, jmethodID method, std::string_view fallback);

    // Return a global reference to the class, or the static method, and log an engine error that names it when it is missing.
    [[nodiscard]] static jclass findClass(JNIEnv& env, const char* name);
    [[nodiscard]] static jmethodID findMethod(JNIEnv& env, jclass owner, const char* name, const char* signature);

    static bool clearException(JNIEnv& env);

    static JavaVM* javaVm;
    static pthread_key_t attachedThreads;
    static std::vector<std::string>& plugins;
    static jclass byteArrayClass;
    static jclass bridgeClass;
    static jmethodID dispatchMethod;
    static jmethodID cancelMethod;
    static jclass pluginsClass;
    static jmethodID reportErrorMethod;
    static jclass textInputClass;
    static jmethodID editMethod;
    static jmethodID finishMethod;
    static jmethodID setVisibleFieldsMethod;
    static jmethodID submitFormMethod;
    static jmethodID showEditMenuMethod;
    static jmethodID hideEditMenuMethod;
    static jclass activityClass;
    static jmethodID lockOrientationMethod;
    static jclass turnScreenClass;
    static jmethodID showTurnScreenMethod;
    static jmethodID hideTurnScreenMethod;
    static jmethodID setStatusBarMethod;
    static jmethodID setSystemGesturesMethod;
    static jmethodID keepScreenOnMethod;
    static jmethodID captureBackMethod;
    static jmethodID systemInfoMethod;
    static jmethodID rumbleGamepadMethod;
    static jmethodID setClipboardMethod;
    static jmethodID clipboardMethod;
    static jmethodID networkRequirementMethod;
    static jmethodID developmentServerMethod;
    static jmethodID launchArgumentsMethod;
    static jclass screensClass;
    static jmethodID openScreenMethod;
    static jmethodID cancelScreenMethod;
    static jclass accessibilityClass;
    static jmethodID updateAccessibilityMethod;
    static jmethodID announceMethod;
    static jclass backgroundAudioClass;
    static jmethodID backgroundAudioDeclaredMethod;
    static jmethodID setBackgroundAudioMethod;
    static jclass backgroundHoldsClass;
    static jmethodID beginBackgroundHoldsMethod;
    static jmethodID endBackgroundHoldsMethod;
    static jclass outputsClass;
    static jmethodID openOutputMethod;
    static jmethodID closeOutputMethod;
    static jclass networkClass;
    static jmethodID localNetworkAllowedMethod;
    static jmethodID relaunchingMethod;
    static std::atomic<bool> accessibilityWanted;
};

} // namespace haylen::platform
