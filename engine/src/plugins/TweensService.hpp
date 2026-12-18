#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Tween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "haylen/tweens/TweensProvider.hpp"

namespace haylen::core {
class LifetimesService;
class TypeDescriptor;
class TypeRegistry;
} // namespace haylen::core

namespace haylen::plugins {

// The provider of `haylen.tweens.Tweens`, which plays the tweens of plugins on the manager of the tweens plugin. A tween keeps its callback until it ends, and its handle goes stale once the update that ended it is over.
class TweensService final : public tweens::TweensProvider {
  public:
    TweensService(core::TweenManager& manager, const core::EasingRegistry& curves) noexcept : tweens(manager), easings(curves) {}

    // Takes the types of the engine and the owners of the kernel once the engine starts the plugin.
    void start(const core::TypeRegistry& engineTypes, const core::LifetimesService& owners) noexcept {
        types = &engineTypes;
        lifetimes = &owners;
    }

    [[nodiscard]] HaylenHandle animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const tweens::TweensClient::Options& options) override;
    void kill(HaylenHandle tween) override;
    void complete(HaylenHandle tween) override;
    void pause(HaylenHandle tween) override;
    void resume(HaylenHandle tween) override;
    void killTag(std::string_view tag) override;
    void setTimeScale(std::string_view tag, float scale) override;
    [[nodiscard]] float getTimeScale(std::string_view tag) noexcept override;
    [[nodiscard]] std::uint32_t getCount() noexcept override;

    // Forgets the tweens that ended, so their handles go stale.
    void forgetEnded();

  private:
    [[nodiscard]] const core::TypeDescriptor& requireObject(HaylenInstance object) const;
    [[nodiscard]] static core::TweenProperty toProperty(const tweens::TweensClient::Options& options);
    [[nodiscard]] std::shared_ptr<core::PropertyTween> makeTween(const core::TypeDescriptor& type, void* object, std::string_view property, const tweens::TweensClient::Options& options) const;
    [[nodiscard]] std::shared_ptr<core::Tween> find(HaylenHandle tween) const;

    core::TweenManager& tweens;
    const core::EasingRegistry& easings;
    const core::TypeRegistry* types = nullptr;
    const core::LifetimesService* lifetimes = nullptr;
    std::unordered_map<HaylenHandle, std::weak_ptr<core::Tween>> started;
    HaylenHandle next = 1;
};

} // namespace haylen::plugins
