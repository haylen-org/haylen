#pragma once

#include <cstdint>
#include <memory>

#include "haylen/math/Color.hpp"
#include "haylen/platform/TurnScreenProvider.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The turn screen of Android, whose system turns and resizes the window of an app on a large screen whatever orientations the app asks for, unless the app is a game or targets an API level below 36. The activity reports the shape of its window, and `HaylenTurnScreen` covers the activity with the screen on the UI thread.
class AndroidTurnScreen final : public TurnScreenProvider {
  public:
    AndroidTurnScreen(std::shared_ptr<AndroidJni> value, std::shared_ptr<const AndroidActivity> reporter);

    [[nodiscard]] bool isWindowShapeFree() noexcept override;
    [[nodiscard]] bool isWindowFillingScreen() noexcept override;
    void show(const TurnScreenClient::Request& value) override;
    void hide() noexcept override;

  private:
    std::shared_ptr<AndroidJni> jni;
    std::shared_ptr<const AndroidActivity> activity;
    AndroidJni::Method showMethod;
    AndroidJni::Method hideMethod;

    [[nodiscard]] static std::int32_t toArgb(const math::Color& value) noexcept;
};

} // namespace haylen::platform
