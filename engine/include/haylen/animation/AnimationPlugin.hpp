#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/animation/BlendNodeClient.hpp"
#include "haylen/animation/BlendNodesProvider.hpp"
#include "haylen/animation/TrackClient.hpp"
#include "haylen/animation/TracksProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::core {
template <typename Provider, typename Client> class NamedRegistry;
} // namespace haylen::core

namespace haylen::animation {

// The built-in plugin `haylen.animation`, which keeps the tracks and the blend nodes that plugins add by name for the animators of both dimensions, through the registries `haylen.animation.Tracks` and `haylen.animation.BlendNodes`.
class AnimationPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.animation.Animation";

    // A track that an animator found by name, with the lifetime that ends when the track leaves its registry.
    struct Track {
        std::string name;
        TrackClient client{};
        core::Lifetime lifetime{};
    };

    // A blend node that an animator found by name, with the lifetime that ends when the blend node leaves its registry.
    struct BlendNode {
        std::string name;
        BlendNodeClient client{};
        core::Lifetime lifetime{};
    };

    AnimationPlugin();
    ~AnimationPlugin() override;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Each finds the entry of the name. Throws `core::ContractError` with `HAYLEN_RESULT_NOT_FOUND` for a name that no plugin added.
    [[nodiscard]] Track findTrack(std::string_view name) const;
    [[nodiscard]] BlendNode findBlendNode(std::string_view name) const;

    // Whether a plugin added a track of the name.
    [[nodiscard]] bool hasTrack(std::string_view name) const;

    // The document of an animation file of JSON from its bytes, such as a `.animgraph` file. Throws `std::invalid_argument` for a file that is no JSON, which names the file with the line and column of the mistake.
    [[nodiscard]] static core::Json readDocument(std::span<const std::uint8_t> bytes, const std::string& path);

  private:
    void addStateGraphType(core::Engine& engine);

    std::unique_ptr<core::NamedRegistry<TracksProvider, TrackClient>> tracks;
    std::unique_ptr<core::NamedRegistry<BlendNodesProvider, BlendNodeClient>> blendNodes;
    HaylenObject lifetimesObject{};
};

} // namespace haylen::animation
