#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/nodes/ComponentPool3D.hpp"
#include "haylen/3d/nodes/ComponentType3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::test {

// A component type as a plugin writes one, for the tests of components: it turns its node around an axis at a speed in radians per second, in the update phase, for every component in one call.
class SpinnerComponent3D final : public nodes3d::ComponentType3D {
  public:
    // The settings of a spinner, which its properties describe.
    struct Spinner {
        float speed = 1.0F;
        math::Vec3 axis = math::Vec3::up();

        static void describe(core::TypeBuilder<Spinner>& type) {
            type.name("SpinnerComponent3D").field<&Spinner::speed>("speed", {.flags = {.serialize = true, .inspect = true}, .unit = "radians per second"}).field<&Spinner::axis>("axis", {.flags = {.serialize = true, .inspect = true}});
        }
    };

    explicit SpinnerComponent3D(core::TypeRegistry& types) : ComponentType3D(describe<Spinner>(types)) {}

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "spinner";
    }
    [[nodiscard]] std::span<const Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::unique_ptr<nodes3d::ComponentPool3D> createPool(nodes3d::NodeTree3D&) const override {
        return std::make_unique<Pool>(*this);
    }

  private:
    class Pool final : public nodes3d::ComponentPool3D {
      public:
        using ComponentPool3D::ComponentPool3D;

        void add(const nodes3d::Node3D&, std::span<const Value> values) override {
            Spinner spinner;
            for (const Value& value : values) {
                value.property->write(&spinner, value.value);
            }

            spinners.push_back(spinner);
        }
        void remove(std::size_t index) override {
            spinners[index] = spinners.back();
            spinners.pop_back();
        }
        [[nodiscard]] core::Variant get(std::size_t index, const core::TypeDescriptor::Property& property) const override {
            return property.read(&spinners[index]);
        }
        void set(std::size_t index, const core::TypeDescriptor::Property& property, const core::Variant& value) override {
            property.write(&spinners[index], value);
        }
        void run(Phase, const Batch& batch) override {
            for (std::size_t index = 0; index < batch.nodes.size(); ++index) {
                if (batch.active[index] == 0) {
                    continue;
                }

                const Spinner& spinner = spinners[index];
                nodes3d::Node3D node = batch.nodes[index];
                node.setRotation(math::Quat::fromAxisAngle(spinner.axis, spinner.speed * batch.deltaSeconds) * node.getRotation());
            }
        }

      private:
        std::vector<Spinner> spinners;
    };

    static constexpr std::array<Phase, 1> kPhases{Phase::Update};
};

} // namespace haylen::test
