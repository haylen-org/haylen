// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `9e13dfbacb0cd71f9f0bc1477599a18d05c3a7a1303805a992960a2a1821e838`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::tweens {

// The client of the interface `haylen.tweens.TweenTrack`, which calls the table of its provider. The values that a tween writes on one target of a plugin, such as the fields of an object of its own, which `animateTrack` of `haylen.tweens.Tweens` plays with the timing, the easing and the callbacks of a tween. The service releases it once the tween ended.
class TweenTrackClient final {
  public:
    static constexpr std::string_view kName = "haylen.tweens.TweenTrack";

    TweenTrackClient() = default;
    explicit TweenTrackClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensTweenTrackTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->begin == nullptr) {
            return "the function \"begin\"";
        }
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        if (table->isAlive == nullptr) {
            return "the function \"isAlive\"";
        }
        if (table->getDistance == nullptr) {
            return "the function \"getDistance\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void begin() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->begin(self, failure.getError());
        failure.check(code, kName, "begin");
    }

    void render(float progress, std::int32_t loops) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, progress, loops, failure.getError());
        failure.check(code, kName, "render");
    }

    [[nodiscard]] bool isAlive() const noexcept {
        return table->isAlive(self);
    }

    [[nodiscard]] float getDistance() const noexcept {
        return table->getDistance(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenTweensTweenTrackTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
