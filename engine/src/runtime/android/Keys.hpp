#pragma once

namespace haylen::platform::android {

// The back button of Android, which reaches the app through the back callback of the activity while the app captures back or edits a text field, and leaves the app with the back animation of the system otherwise. Every other key arrives through `InputEvents`.
class Keys final {
  public:
    // Hands a press of back to the runtime for the back callback of the activity, which Android calls from its UI thread once the back gesture completes. The app hears it as escape, which the UI reads as `uiCancel`.
    static void receiveBack();

    // Hands the press or the release of back on a TV remote to the runtime, which the app hears as escape held from one to the other, so the gesture `back` of the return hold may count it.
    static void receiveBackKey(bool down);
};

} // namespace haylen::platform::android
