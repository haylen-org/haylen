// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `8e0e8177dc98445e96997c92d1d81d6c9eb832f562e30f2f1f1b3413037b638f`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// The client of the interface `haylen.particles3d.Module3D`, which calls the table of its provider. A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`.
class Module3DClient final {
  public:
    // The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in meters in the world, or relative to the emitter for an emitter in local space.
    struct Step {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_MODULE3D_STEP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Module3D.Step";

        float deltaSeconds{};
        std::uint32_t count{};
        haylen::math::Vec3 center{};
        varn_dataview* positions = nullptr;
        varn_dataview* velocities = nullptr;
        varn_dataview* ages = nullptr;
        varn_dataview* lifetimes = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DModule3DStep toC(const Step& value) noexcept {
            HaylenParticles3DModule3DStep result{};
            result.header.type = kType;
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
        [[nodiscard]] static Step fromC(const HaylenParticles3DModule3DStep& value) noexcept {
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

    static constexpr std::string_view kName = "haylen.particles3d.Module3D";

    Module3DClient() = default;
    explicit Module3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles3DModule3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->update == nullptr && table->getKernel == nullptr) {
            return "one of the functions \"update\" and \"getKernel\"";
        }
        if ((table->getKernel == nullptr) != (table->getKernelProgram == nullptr)) {
            return "all of the functions \"getKernel\" and \"getKernelProgram\" or none of them";
        }
        return {};
    }

    void update(const Module3DClient::Step& step) const {
        if (table->update == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The module runs on the GPU alone.");
        }
        const HaylenParticles3DModule3DStep stepValue = Module3DClient::Step::toC(step);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &stepValue, failure.getError());
        failure.check(code, kName, "update");
    }

    [[nodiscard]] std::span<const std::byte> getKernel() const noexcept {
        if (table->getKernel == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getKernel(self));
    }

    [[nodiscard]] std::string_view getKernelProgram() const noexcept {
        if (table->getKernelProgram == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getKernelProgram(self));
    }

  private:
    const HaylenParticles3DModule3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles3d
