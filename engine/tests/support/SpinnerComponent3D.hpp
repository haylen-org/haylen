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
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::test {

// A component type as a plugin writes one, for the tests of components: it turns its node around an axis at a speed in radians per second, in the update phase, for every component in one call.
class SpinnerComponent3D final : public nodes::ComponentType {
  public:
    // The values of one spinner, whose speed is in radians per second.
    struct Spin {
        float speed = 1.0F;
        math::Vec3 axis = math::Vec3::up();

        static void describe(core::TypeBuilder<Spin>& type) {
            type.name("SpinnerComponent3D");
            type.field<&Spin::speed>("speed", {.flags = {.serialize = true}});
            type.field<&Spin::axis>("axis", {.flags = {.serialize = true}});
        }
    };

    explicit SpinnerComponent3D(core::TypeRegistry& registry) : ComponentType(registry.add<Spin>()) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "spinner";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree&) const override {
        return std::make_unique<Pool>(*this);
    }

  private:
    class Pool final : public nodes::ComponentPool {
      public:
        explicit Pool(const SpinnerComponent3D& spinnerType) noexcept : ComponentPool(spinnerType) {}

        [[nodiscard]] std::size_t size() const noexcept override {
            return spins.size();
        }
        void add(const nodes::Node&) override {
            spins.emplace_back();
        }
        void remove(std::size_t index) override {
            spins[index] = spins.back();
            spins.pop_back();
        }
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &spins[index];
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &spins[index];
        }
        void run(nodes::Phase, const Batch& batch) override {
            for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
                if (batch.active[index] == 0) {
                    continue;
                }

                nodes3d::Node3D node = nodes3d::Node3D::from(batch.nodes[index]);
                node.setRotation(math::Quat::fromAxisAngle(spins[index].axis, spins[index].speed * batch.deltaSeconds) * node.getRotation());
            }
        }

      private:
        std::vector<Spin> spins;
    };

    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};
};

} // namespace haylen::test
