#pragma once

#include <cstdint>
#include <memory>

#include "haylen/math/Color.hpp"
#include "haylen/platform/TurnScreenProvider.hpp"
#include "runtime/android/Activity.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The turn screen of Android, whose system turns and resizes the window of an app on a large screen whatever orientations the app asks for, unless the app is a game or targets an API level below 36. The activity reports the shape of its window, and `HaylenTurnScreen` covers the activity with the screen on the UI thread.
class TurnScreen final : public TurnScreenProvider {
  public:
    TurnScreen(std::shared_ptr<Jni> value, std::shared_ptr<const Activity> reporter);

    [[nodiscard]] bool isWindowShapeFree() noexcept override;
    [[nodiscard]] bool isWindowFillingScreen() noexcept override;
    void show(const TurnScreenClient::Request& value) override;
    void hide() noexcept override;

  private:
    std::shared_ptr<Jni> jni;
    std::shared_ptr<const Activity> activity;
    Jni::Method showMethod;
    Jni::Method hideMethod;

    [[nodiscard]] static std::int32_t toArgb(const math::Color& value) noexcept;
};

} // namespace haylen::platform::android
