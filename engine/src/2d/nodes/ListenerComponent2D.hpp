#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes2d {

// The `listener2d` component type of 2D nodes: it places the listener of the audio of the app, whichever mixer plays it, at the world position of its node after the scenes update, on the plane at `z` 0, with its right along the world rotation of the node. A tree places the listener from one node in a frame, the first that holds an active listener, so an app keeps one listener on at a time.
class ListenerComponent2D final : public nodes::ComponentType {
  public:
    // The values of a listener: whether it gives the mixer the velocity that it measures from the motion of its node, which the Doppler effect reads.
    struct Settings {
        bool doppler = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One listener: its settings and the world position of its node in the frame before, from which it measures the velocity.
    struct Entry {
        Settings settings{};
        std::optional<math::Vec2> previous{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ListenerComponent2D& listenerType, NodeTree2D& owner, audio::MixerClient sound);

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;

        // Places the listener at the first active listener.
        void run(nodes::Phase phase, const Batch& batch) override;

      private:
        // The turn of a listener at the placement.
        [[nodiscard]] static float getTurn(const NodePlacement2D& placement) noexcept;

        NodeTree2D& tree;
        audio::MixerClient mixer;
        std::vector<Entry> entries;
    };

    // Registers the values of a listener in the types of the engine, and places the listener of the mixer of the app.
    ListenerComponent2D(core::TypeRegistry& types, audio::MixerClient sound);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "listener2d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    audio::MixerClient mixer;
};

} // namespace haylen::nodes2d
