#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/InterpolatorRegistry.hpp"
#include "haylen/core/MotionRegistry.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Tween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenTrackClient.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "haylen/tweens/TweensProvider.hpp"

namespace haylen::core {
class TypeDescriptor;
class TypeRegistry;
} // namespace haylen::core

namespace haylen::tweens {

// The provider of `haylen.tweens.Tweens`, which plays the tweens of plugins on the manager of the tweens plugin. A tween keeps its callback until it ends, and its handle goes stale once the update that ended it is over.
class TweensService final : public TweensProvider {
  public:
    TweensService(core::TweenManager& manager, const core::EasingRegistry& curves, const core::InterpolatorRegistry& blends, const core::MotionRegistry& shapes) noexcept : tweens(manager), easings(curves), interpolators(blends), motions(shapes) {}

    // Takes the types of the engine and the owners of the kernel once the engine starts the plugin.
    void start(const core::TypeRegistry& engineTypes, const core::Owners& value) noexcept {
        types = &engineTypes;
        owners = value;
    }

    [[nodiscard]] HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) override;
    [[nodiscard]] HaylenHandle animateTrack(TweenTrackClient track, HaylenCallback finished, const TweensClient::Options& options) override;
    void cancel(HaylenHandle tween) override;
    void complete(HaylenHandle tween) override;
    void pause(HaylenHandle tween) override;
    void resume(HaylenHandle tween) override;
    void restart(HaylenHandle tween) override;
    void reverse(HaylenHandle tween) override;
    void seek(HaylenHandle tween, double seconds) override;
    void setProgress(HaylenHandle tween, float progress) override;
    void setTweenTimeScale(HaylenHandle tween, float scale) override;
    [[nodiscard]] TweensClient::State getState(HaylenHandle tween) override;
    void cancelTag(std::string_view tag) override;
    [[nodiscard]] HaylenHandle play(TweenClient tween) override;
    void overwrite(HaylenHandle tween) override;
    void completeTag(std::string_view tag, const TweensClient::Completion& options) override;
    void pauseTag(std::string_view tag) override;
    void resumeTag(std::string_view tag) override;
    void cancelAll() override;
    void setTagTimeScale(std::string_view tag, float scale) override;
    [[nodiscard]] float getTagTimeScale(std::string_view tag) noexcept override;
    [[nodiscard]] std::uint32_t getCount() noexcept override;

    // Forgets the tweens that ended, so their handles go stale.
    void forgetEnded();

  private:
    // A tween that the service started, with the tween of properties that `overwrite` takes when the tween is one.
    struct Played {
        std::weak_ptr<core::Tween> tween;
        std::weak_ptr<core::PropertyTween> property;
    };

    [[nodiscard]] HaylenHandle keep(const std::shared_ptr<core::Tween>& tween, const std::shared_ptr<core::PropertyTween>& property);
    [[nodiscard]] const core::TypeDescriptor& requireObject(HaylenInstance object) const;
    [[nodiscard]] core::TweenProperty toProperty(const TweensClient::Options& options) const;
    [[nodiscard]] std::shared_ptr<core::PropertyTween> makeTween(const core::TypeDescriptor& type, void* object, std::string_view property, const TweensClient::Options& options, std::function<core::ProcessMode()> parentMode) const;
    void configure(core::PropertyTween& tween, const TweensClient::Options& options, std::function<core::ProcessMode()> parentMode) const;
    [[nodiscard]] HaylenHandle run(const std::shared_ptr<core::PropertyTween>& tween, const std::shared_ptr<core::ContractCallback>& callback);
    [[nodiscard]] std::shared_ptr<core::Tween> find(HaylenHandle tween) const;

    core::TweenManager& tweens;
    const core::EasingRegistry& easings;
    const core::InterpolatorRegistry& interpolators;
    const core::MotionRegistry& motions;
    const core::TypeRegistry* types = nullptr;
    std::optional<core::Owners> owners;
    std::unordered_map<HaylenHandle, Played> started;
    HaylenHandle next = 1;
};

} // namespace haylen::tweens
