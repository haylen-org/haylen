// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `13f2d669ef911856ea0798f0eb3f51cdf4df10d8d7357fe72adef0ef4678fee3`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/particles/ModuleClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles2d {

// The base of an implementation of `haylen.particles2d.Module`, whose object fills the table of the contract with the functions of the class.
class ModuleProvider {
  public:
    virtual ~ModuleProvider() = default;

    ModuleProvider(const ModuleProvider&) = delete;
    ModuleProvider& operator=(const ModuleProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ModuleClient getClient() noexcept {
        return ModuleClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ModuleProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ModuleProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const ModuleClient::Step& step) = 0;
    [[nodiscard]] virtual std::span<const std::byte> getKernel() noexcept = 0;
    [[nodiscard]] virtual std::string_view getKernelProgram() noexcept = 0;

  protected:
    ModuleProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenParticles2DModuleStep* step, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ModuleClient::kName, "update", {{step == nullptr ? nullptr : &step->header, HAYLEN_PARTICLES2D_MODULE_STEP_TYPE, "haylen.particles2d.Module.Step"}}}, [&] {
            haylen::core::ContractChain::requireKnown(step->header.next, static_cast<ModuleProvider*>(self)->getKnownChains(), ModuleClient::kName, "update");
            static_cast<ModuleProvider*>(self)->update(ModuleClient::Step::fromC(*step));
        });
        // clang-format on
    }

    static HaylenBytes getKernelEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModuleClient::kName, "getKernel", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ModuleProvider*>(self)->getKernel()); });
    }

    static HaylenString getKernelProgramEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ModuleClient::kName, "getKernelProgram", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<ModuleProvider*>(self)->getKernelProgram()); });
    }

    [[nodiscard]] static const HaylenParticles2DModuleTable& getTable() noexcept {
        static constexpr HaylenParticles2DModuleTable table{.update = &ModuleProvider::updateEntry, .getKernel = &ModuleProvider::getKernelEntry, .getKernelProgram = &ModuleProvider::getKernelProgramEntry};
        return table;
    }
};

} // namespace haylen::particles2d
