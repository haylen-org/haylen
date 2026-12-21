// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `76276ed1f41ee90a84723f2527c0c1f943fd4312cc48bb5c68345c0985f69fb1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTweens.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/tweens/LoopMode.hpp"

namespace haylen::tweens {

// The client of the service `haylen.tweens.Tweens`, which calls the table of its provider. The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag.
class TweensClient final {
  public:
    // What the callback of a tween receives once the tween ends.
    struct Finished {
        HaylenHandle tween{};
        bool completed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTweensTweensFinished toC(const Finished& value) noexcept {
            HaylenTweensTweensFinished result{};
            result.header.type = HAYLEN_TWEENS_TWEENS_FINISHED_TYPE;
            result.header.next = value.next;
            result.tween = value.tween;
            result.completed = value.completed;
            return result;
        }
        [[nodiscard]] static Finished fromC(const HaylenTweensTweensFinished& value) noexcept {
            Finished result;
            result.tween = value.tween;
            result.completed = value.completed;
            result.next = value.header.next;
            return result;
        }
    };

    // How a tween plays.
    struct Options {
        core::Variant from{};
        core::Variant to{};
        float duration{};
        float delay{};
        std::string_view ease{};
        std::int32_t repeatCount{};
        LoopMode loopMode{};
        core::ProcessMode processMode{};
        bool unscaled{};
        std::string_view tag{};
        HaylenOwner target{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTweensTweensOptions toC(const Options& value) {
            HaylenTweensTweensOptions result{};
            result.header.type = HAYLEN_TWEENS_TWEENS_OPTIONS_TYPE;
            result.header.next = value.next;
            result.from = core::ContractValues::toC(value.from);
            result.to = core::ContractValues::toC(value.to);
            result.duration = value.duration;
            result.delay = value.delay;
            result.ease = core::ContractValues::toC(value.ease);
            result.repeatCount = value.repeatCount;
            result.loopMode = static_cast<std::uint32_t>(value.loopMode);
            result.processMode = static_cast<std::uint32_t>(value.processMode);
            result.unscaled = value.unscaled;
            result.tag = core::ContractValues::toC(value.tag);
            result.target = value.target;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenTweensTweensOptions& value) {
            Options result;
            result.from = core::ContractValues::fromC(value.from);
            result.to = core::ContractValues::fromC(value.to);
            result.duration = value.duration;
            result.delay = value.delay;
            result.ease = core::ContractValues::fromC(value.ease);
            result.repeatCount = value.repeatCount;
            result.loopMode = static_cast<LoopMode>(value.loopMode);
            result.processMode = static_cast<core::ProcessMode>(value.processMode);
            result.unscaled = value.unscaled;
            result.tag = core::ContractValues::fromC(value.tag);
            result.target = value.target;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.tweens.Tweens";

    TweensClient() = default;
    explicit TweensClient(HaylenObject object) noexcept : table(static_cast<const HaylenTweensTweensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) const {
        const HaylenTweensTweensOptions optionsValue = TweensClient::Options::toC(options);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->animate(self, object, core::ContractValues::toC(property), finished, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "animate");
        return result;
    }

    void cancel(HaylenHandle tween) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, tween, failure.getError());
        failure.check(code, kName, "cancel");
    }

    void complete(HaylenHandle tween) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->complete(self, tween, failure.getError());
        failure.check(code, kName, "complete");
    }

    void pause(HaylenHandle tween) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->pause(self, tween, failure.getError());
        failure.check(code, kName, "pause");
    }

    void resume(HaylenHandle tween) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->resume(self, tween, failure.getError());
        failure.check(code, kName, "resume");
    }

    void cancelTag(std::string_view tag) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancelTag(self, core::ContractValues::toC(tag), failure.getError());
        failure.check(code, kName, "cancelTag");
    }

    void setTimeScale(std::string_view tag, float scale) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTimeScale(self, core::ContractValues::toC(tag), scale, failure.getError());
        failure.check(code, kName, "setTimeScale");
    }

    [[nodiscard]] float getTimeScale(std::string_view tag) const noexcept {
        return table->getTimeScale(self, core::ContractValues::toC(tag));
    }

    [[nodiscard]] std::uint32_t getCount() const noexcept {
        return table->getCount(self);
    }

  private:
    const HaylenTweensTweensTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::tweens
