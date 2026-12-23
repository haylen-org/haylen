#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes3d {

// The `listener3d` component type of 3D nodes: it places the listener of the audio of the app, whichever mixer plays it, at the world position of its node after the scenes update, facing the `-z` of the node with its `+y` up, as a camera faces. A tree places the listener from one node in a frame, the first that holds an active listener, so an app keeps one listener on at a time.
class ListenerComponent3D final : public nodes::ComponentType {
  public:
    // The values of a listener: whether it gives the mixer the velocity that it measures from the motion of its node, which the Doppler effect reads.
    struct Settings {
        bool doppler = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One listener: its settings, its node and the world position of its node in the frame before, from which it measures the velocity.
    struct Entry {
        Settings settings{};
        Node3D node{};
        std::optional<math::Vec3> previous{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const ListenerComponent3D& listenerType, NodeTree3D& tree, audio::MixerClient sound);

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
        void shiftOrigin(const math::DVec3& offset);

        audio::MixerClient mixer;
        std::vector<Entry> entries;

        // Whether a listener of the tree placed the one of the mixer when the components last ran.
        bool placing = false;
        core::Connection shifted;
    };

    // Registers the values of a listener in the types of the engine, and places the listener of the mixer of the app.
    ListenerComponent3D(core::TypeRegistry& types, audio::MixerClient sound);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "listener3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::AfterTransforms};

    audio::MixerClient mixer;
};

} // namespace haylen::nodes3d
