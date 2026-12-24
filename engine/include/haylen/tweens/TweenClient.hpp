// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `681820835e09794ef34d2d2317293b2e5614f996f1b6a1f86a8186f2caeb03dd`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/ProcessMode.hpp"

namespace haylen::tweens {

// The client of the interface `haylen.tweens.Tween`, which calls the table of its provider. A tween that its maker built whole and that a service of tweens plays, such as a tween of scripts with its tracks, its timeline and its callbacks. The service decides when it advances by its time source, its process mode, the time scale of its tag and the reduced motion of the system.
class TweenClient final {
  public:
    // The clock that advances a tween.
    enum class TimeSource : std::uint32_t {
        Scaled,
        Unscaled,
        FixedStep,
    };

    static constexpr std::string_view kName = "haylen.tweens.Tween";

    TweenClient() = default;
    explicit TweenClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensTweenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getTag == nullptr) {
            return "the function \"getTag\"";
        }
        if (table->getProcessMode == nullptr) {
            return "the function \"getProcessMode\"";
        }
        if (table->getTimeSource == nullptr) {
            return "the function \"getTimeSource\"";
        }
        if (table->getMotionReduction == nullptr) {
            return "the function \"getMotionReduction\"";
        }
        if (table->isPlaying == nullptr) {
            return "the function \"isPlaying\"";
        }
        if (table->isAlive == nullptr) {
            return "the function \"isAlive\"";
        }
        if (table->isOwnerEnded == nullptr) {
            return "the function \"isOwnerEnded\"";
        }
        if (table->advance == nullptr) {
            return "the function \"advance\"";
        }
        if (table->complete == nullptr) {
            return "the function \"complete\"";
        }
        if (table->cancel == nullptr) {
            return "the function \"cancel\"";
        }
        if (table->pause == nullptr) {
            return "the function \"pause\"";
        }
        if (table->resume == nullptr) {
            return "the function \"resume\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view getTag() const noexcept {
        return haylen::core::ContractValues::fromC(table->getTag(self));
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode() const noexcept {
        return static_cast<haylen::core::ProcessMode>(table->getProcessMode(self));
    }

    [[nodiscard]] TweenClient::TimeSource getTimeSource() const noexcept {
        return static_cast<TweenClient::TimeSource>(table->getTimeSource(self));
    }

    [[nodiscard]] haylen::core::MotionReduction getMotionReduction() const noexcept {
        return static_cast<haylen::core::MotionReduction>(table->getMotionReduction(self));
    }

    [[nodiscard]] bool isPlaying() const noexcept {
        return table->isPlaying(self);
    }

    [[nodiscard]] bool isAlive() const noexcept {
        return table->isAlive(self);
    }

    [[nodiscard]] bool isOwnerEnded() const noexcept {
        return table->isOwnerEnded(self);
    }

    void advance(float seconds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->advance(self, seconds, failure.getError());
        failure.check(code, kName, "advance");
    }

    void complete(bool withCallbacks) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->complete(self, withCallbacks, failure.getError());
        failure.check(code, kName, "complete");
    }

    void cancel() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, failure.getError());
        failure.check(code, kName, "cancel");
    }

    void pause() const noexcept {
        table->pause(self);
    }

    void resume() const noexcept {
        table->resume(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenTweensTweenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens

namespace haylen::core {

template <> struct EnumNames<haylen::tweens::TweenClient::TimeSource> : EnumTable<haylen::tweens::TweenClient::TimeSource> {
    static constexpr std::array<Entry, 3> kNames{{{"scaled", Value::Scaled}, {"unscaled", Value::Unscaled}, {"fixedStep", Value::FixedStep}}};
};

} // namespace haylen::core
