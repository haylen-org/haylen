// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `9570b7337ea6c5923973b4b5e2ffc028b8d359a688b6878b50ae52f3737bc112`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::particles2d {

// The client of the interface `haylen.particles2d.Module2D`, which calls the table of its provider. A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`.
class Module2DClient final {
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

        [[nodiscard]] static HaylenParticles2DModule2DStep toC(const Step& value) noexcept {
            HaylenParticles2DModule2DStep result{};
            result.header.type = HAYLEN_PARTICLES2D_MODULE2D_STEP_TYPE;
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
        [[nodiscard]] static Step fromC(const HaylenParticles2DModule2DStep& value) noexcept {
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

    static constexpr std::string_view kName = "haylen.particles2d.Module2D";

    Module2DClient() = default;
    explicit Module2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles2DModule2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void update(const Module2DClient::Step& step) const {
        const HaylenParticles2DModule2DStep stepValue = Module2DClient::Step::toC(step);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &stepValue, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] std::span<const std::byte> getKernel() const noexcept {
        return haylen::core::ContractValues::fromC(table->getKernel(self));
    }

    [[nodiscard]] std::string_view getKernelProgram() const noexcept {
        return haylen::core::ContractValues::fromC(table->getKernelProgram(self));
    }

  private:
    const HaylenParticles2DModule2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles2d
