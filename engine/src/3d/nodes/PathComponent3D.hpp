#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "3d/nodes/PathCurve3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/Path3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes3d {

// The `path3d` component type of 3D nodes: a curve in the space of its node, which the nodes with a `pathFollower3d` component travel and the debug drawing `paths3d` shows. It runs in no phase, since its followers read it.
class PathComponent3D final : public nodes::ComponentType {
  public:
    // The points and the options of the curve, how what stands on it turns, and the turn around the direction of travel at each joint of its segments, in radians by the right hand.
    struct Settings {
        std::vector<math::Vec3> points{};
        math::Spline3D::Options curve{};
        std::vector<float> tilts{};
        Path3D::Orientation orientation = Path3D::Orientation::Upright;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    // One path, whose curve is null while it has no points.
    struct Entry {
        Node3D node{};
        Settings settings{};
        std::shared_ptr<const PathCurve3D> curve{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const PathComponent3D& pathType) noexcept : ComponentPool(pathType) {}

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

        // Builds the curve from its points. Throws `std::invalid_argument` as `math::Spline3D` and `PathCurve3D` do.
        void apply(std::size_t index) override;
        void run(nodes::Phase, const Batch&) override {}

        [[nodiscard]] Entry& at(std::size_t index) noexcept {
            return entries[index];
        }
        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

      private:
        std::vector<Entry> entries;
    };

    // Registers the values of a path in the types of the engine.
    explicit PathComponent3D(core::TypeRegistry& types);

    // The curve of a component of this type, or null for a path without points. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static std::shared_ptr<const PathCurve3D> findCurve(const nodes::Component& component);

    // Takes the points and the options of a curve, and keeps the curve it had when they do not go with the rest of its values.
    static void setSpline(const nodes::Component& component, const math::Spline3D& spline);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "path3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return {};
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
};

} // namespace haylen::nodes3d
