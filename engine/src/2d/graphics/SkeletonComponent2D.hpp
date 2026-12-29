#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/DrawablePool2D.hpp"
#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::graphics2d {

// The `skeleton2d` component type of 2D nodes: it draws the pose of the `animator2d` component of its node through a skeleton renderer, placed by the world transform of the node, tinted by its color and the world color of the node, and in its layer added to the world layer of the node. A node without an animator, or with an animator without a skeleton, draws nothing.
class SkeletonComponent2D final : public nodes::ComponentType {
  public:
    struct Settings {
        math::Color color = math::Color::white();
        int layer = 0;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    struct Entry {
        Settings settings{};
        nodes::Node node{};
    };

    class Pool final : public DrawablePool2D {
      public:
        explicit Pool(const SkeletonComponent2D& skeletonType) noexcept : DrawablePool2D(skeletonType) {}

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
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        // The area of the regions and meshes of the pose in the space of the node, or nothing without a pose to draw.
        [[nodiscard]] std::optional<Bounds> getBounds(std::size_t index, const nodes2d::WorldState2D& world) const override;
        [[nodiscard]] Standing getStanding(std::size_t index, const nodes2d::WorldState2D& world) const override;
        void draw(Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) override;

      private:
        std::vector<Entry> entries;

        // Measuring a pose builds its vertices as drawing does, so both share the vertices of one skeleton renderer.
        mutable SkeletonRenderer2D skeletons;
    };

    // Registers the values of a skeleton in the types of the engine.
    explicit SkeletonComponent2D(core::TypeRegistry& types);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "skeleton2d";
    }
    [[nodiscard]] std::string_view getGroup() const noexcept override {
        return DrawablePool2D::kGroup;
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
