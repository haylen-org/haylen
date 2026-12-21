// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `e377ef26af62bd2e104165a3008ec6f46542d0dac74e9399580449143ee00bc7`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::particles2d {

// The client of the interface `haylen.particles2d.Module`, which calls the table of its provider. A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire.
class ModuleClient final {
  public:
    // The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in the units of the world, or relative to the emitter for an emitter in local space.
    struct Step {
        float deltaSeconds{};
        std::uint32_t count{};
        haylen::math::Vec2 center{};
        varn_dataview* positions = nullptr;
        varn_dataview* velocities = nullptr;
        varn_dataview* ages = nullptr;
        varn_dataview* lifetimes = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles2DModuleStep toC(const Step& value) noexcept {
            HaylenParticles2DModuleStep result{};
            result.header.type = HAYLEN_PARTICLES2D_MODULE_STEP_TYPE;
            result.header.next = value.next;
            result.deltaSeconds = value.deltaSeconds;
            result.count = value.count;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.positions = value.positions;
            result.velocities = value.velocities;
            result.ages = value.ages;
            result.lifetimes = value.lifetimes;
            return result;
        }
        [[nodiscard]] static Step fromC(const HaylenParticles2DModuleStep& value) noexcept {
            Step result;
            result.deltaSeconds = value.deltaSeconds;
            result.count = value.count;
            result.center = haylen::core::ContractValues::fromC(value.center);
            result.positions = value.positions;
            result.velocities = value.velocities;
            result.ages = value.ages;
            result.lifetimes = value.lifetimes;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.particles2d.Module";

    ModuleClient() = default;
    explicit ModuleClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles2DModuleTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void update(const ModuleClient::Step& step) const {
        const HaylenParticles2DModuleStep stepValue = ModuleClient::Step::toC(step);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &stepValue, failure.getError());
        failure.check(code, kName, "update");
    }

  private:
    const HaylenParticles2DModuleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles2d
