// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `53b670238a9710dcdd2a25749166f09f5d9bdbb536ad9ffac160e8ad0c05664a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.FrameDriver`, which calls the table of its provider. Decides when the frames of the app start, which the runtime of every platform and of every port asks whenever the platform offers a frame: at each refresh that the display reports, such as the display link of Apple platforms, the Choreographer of Android and the animation frames of a page, or at each turn of a loop that waits on its own, such as the loop of the headless platform. The process provides the driver of the engine, which plays the offers that the frame rate of the app keeps, as `window.frameRate` of `haylen.json` and the app ask for, and advances each frame by the seconds that the offers measured since the frame before it. A plugin of the process wraps it to start the frames itself, such as a runtime of XR that waits for the frame of the headset and advances each frame by the period of its display, or a pacer of a studio that keeps a fixed step.
class FrameDriverClient final {
  public:
    // Whether a frame starts at the offer, and the seconds it advances the app.
    struct Start {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_FRAME_DRIVER_START_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.FrameDriver.Start";

        bool plays{};
        double seconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformFrameDriverStart toC(const Start& value) noexcept {
            HaylenPlatformFrameDriverStart result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plays = value.plays;
            result.seconds = value.seconds;
            return result;
        }
        [[nodiscard]] static Start fromC(const HaylenPlatformFrameDriverStart& value) noexcept {
            Start result;
            result.plays = value.plays;
            result.seconds = value.seconds;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.FrameDriver";

    FrameDriverClient() = default;
    explicit FrameDriverClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformFrameDriverTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setFrameRate(std::int32_t framesPerSecond) const noexcept {
        table->setFrameRate(self, framesPerSecond);
    }

    [[nodiscard]] FrameDriverClient::Start offer(double time, double seconds) const noexcept {
        HaylenPlatformFrameDriverStart result{};
        table->offer(self, time, seconds, &result);
        return FrameDriverClient::Start::fromC(result);
    }

    [[nodiscard]] double getWaitSeconds(double time) const noexcept {
        return table->getWaitSeconds(self, time);
    }

  private:
    const HaylenPlatformFrameDriverTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
