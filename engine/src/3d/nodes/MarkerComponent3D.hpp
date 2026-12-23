#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::nodes3d {

// The `marker3d` component type of 3D nodes: it marks a place that the scene shows nothing at, such as where the player starts, a door leads or a camera stops, which the debug drawing `markers3d` shows with its axes and its name.
class MarkerComponent3D final : public nodes::ComponentType {
  public:
    // How the debug drawing shows a marker: the length of its axes, the color of its sphere and of its name, and whether it writes the name.
    struct Settings {
        float size = 0.25F;
        math::Color color{1.0F, 0.75F, 0.1F, 1.0F};
        bool label = true;

        static void describe(core::TypeBuilder<Settings>& type);
    };

    struct Entry {
        Node3D node{};
        Settings settings{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const MarkerComponent3D& markerType) noexcept : ComponentPool(markerType) {}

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

        // Throws `std::invalid_argument` for a size that is not finite and above 0.
        void apply(std::size_t index) override;
        void run(nodes::Phase, const Batch&) override {}

        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

      private:
        std::vector<Entry> entries;
    };

    // Registers the values of a marker in the types of the engine.
    explicit MarkerComponent3D(core::TypeRegistry& types);

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "marker3d";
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
