#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/LitPool2D.hpp"
#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::graphics2d {

// The `occluder2d` component type of 2D nodes: an outline in the space of its node that blocks the lights with shadows of the lit canvases that the tree of its node draws into. The outline moves, turns, scales and mirrors with its node, and it stays where it is in memory until its points change.
class OccluderComponent2D final : public nodes::ComponentType {
  public:
    // The options of the outline, whose place, turn and scale come from the node.
    struct Settings {
        lighting2d::Occluder2D occluder{};

        static void describe(core::TypeBuilder<Settings>& type);
    };

    class Pool final : public LitPool2D {
      public:
        explicit Pool(const OccluderComponent2D& occluderType) noexcept : LitPool2D(occluderType) {}

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index];
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index];
        }

        // Throws as `lighting2d::Occluder2D::validate` does for points that make no outline, while an occluder without points blocks nothing.
        void apply(std::size_t index) override;
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // An occluder outside the view still shades what a light outside of it reaches, so every occluder of a visible node draws, and each light leaves out the ones past its reach.
        bool draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world, const math::Rect2D& view) override;

        // The outline at the world state of its node, or null for one that blocks nothing, which holds until the next call for the same component.
        [[nodiscard]] const lighting2d::Occluder2D* place(std::size_t index, const nodes2d::WorldState2D& world);

      private:
        std::vector<Settings> entries;
    };

    // Registers the values of an occluder in the types of the engine.
    explicit OccluderComponent2D(core::TypeRegistry& types);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "occluder2d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::TwoD};
};

} // namespace haylen::graphics2d
