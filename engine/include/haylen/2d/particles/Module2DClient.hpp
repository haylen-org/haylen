// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `6543e23cb4d6fcb24756ceef12f0974cc46e29a725c0b62c00de04bd99a86996`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles2D.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles2d {

// The client of the interface `haylen.particles2d.Module2D`, which calls the table of its provider. A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`.
class Module2DClient final {
  public:
    // The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in the units of the world, or relative to the emitter for an emitter in local space.
    struct Step {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES2D_MODULE2D_STEP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles2d.Module2D.Step";

        float deltaSeconds{};
        std::uint32_t count{};
        haylen::math::Vec2 center{};
        varn_dataview* positions = nullptr;
        varn_dataview* velocities = nullptr;
        varn_dataview* ages = nullptr;
        varn_dataview* lifetimes = nullptr;
        std::uint64_t emitter{};
        std::span<const HaylenVec4> options{};
        varn_dataview* rotations = nullptr;
        varn_dataview* spins = nullptr;
        varn_dataview* startSizes = nullptr;
        varn_dataview* endSizes = nullptr;
        varn_dataview* tints = nullptr;
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles2DModule2DStep toC(const Step& value) noexcept {
            HaylenParticles2DModule2DStep result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.deltaSeconds = value.deltaSeconds;
            result.count = value.count;
            result.center = haylen::core::ContractValues::toC(value.center);
            result.positions = value.positions;
            result.velocities = value.velocities;
            result.ages = value.ages;
            result.lifetimes = value.lifetimes;
            result.emitter = value.emitter;
            result.options = value.options.data();
            result.optionsCount = value.options.size();
            result.rotations = value.rotations;
            result.spins = value.spins;
            result.startSizes = value.startSizes;
            result.endSizes = value.endSizes;
            result.tints = value.tints;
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
            result.emitter = value.emitter;
            result.options = value.optionsCount == 0 ? std::span<const HaylenVec4>() : std::span<const HaylenVec4>(value.options, value.optionsCount);
            result.rotations = value.rotations;
            result.spins = value.spins;
            result.startSizes = value.startSizes;
            result.endSizes = value.endSizes;
            result.tints = value.tints;
            result.next = value.header.next;
            return result;
        }
    };

    // An option that a module takes, which an emitter gives by its name.
    struct Option {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES2D_MODULE2D_OPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles2d.Module2D.Option";

        std::string_view name{};
        haylen::math::Vec4 value{};
        std::uint32_t size{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles2DModule2DOption toC(const Option& value) noexcept {
            HaylenParticles2DModule2DOption result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.value = haylen::core::ContractValues::toC(value.value);
            result.size = value.size;
            return result;
        }
        [[nodiscard]] static Option fromC(const HaylenParticles2DModule2DOption& value) noexcept {
            Option result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.size = value.size;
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

    void update(const Module2DClient::Step& step) const {
        if (table->update == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The module runs on the GPU alone.");
        }
        const HaylenParticles2DModule2DStep stepValue = Module2DClient::Step::toC(step);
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

    void listOptions(HaylenSink options) const noexcept {
        if (table->listOptions == nullptr) {
            return;
        }
        table->listOptions(self, options);
    }

  private:
    const HaylenParticles2DModule2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles2d
