// The command "haylen engine contract" generates this file from `engine/contract/particles2d.json`, and the digest of the rest of the file is `48c35bae9f264f0fcf2e8495f5c0541b60dc729d3c7f008672c8b0868ce32f81`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/particles/Module2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles2d {

// The base of an implementation of `haylen.particles2d.Module2D`, whose object fills the table of the contract with the functions of the class.
class Module2DProvider {
  public:
    virtual ~Module2DProvider() = default;

    Module2DProvider(const Module2DProvider&) = delete;
    Module2DProvider& operator=(const Module2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Module2DClient getClient() noexcept {
        return Module2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Module2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Module2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const Module2DClient::Step& /*step*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The module runs on the GPU alone.");
    }
    [[nodiscard]] virtual std::span<const std::byte> getKernel() noexcept {
        return {};
    }
    [[nodiscard]] virtual std::string_view getKernelProgram() noexcept {
        return {};
    }
    virtual void listOptions(HaylenSink /*options*/) noexcept {}

  protected:
    Module2DProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenParticles2DModule2DStep* step, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Module2DClient::kName, "update", {{step == nullptr ? nullptr : &step->header, HAYLEN_PARTICLES2D_MODULE2D_STEP_TYPE, "haylen.particles2d.Module2D.Step"}}}, [&] {
            haylen::core::ContractChain::requireKnown(step->header.next, static_cast<Module2DProvider*>(self)->getKnownChains(), Module2DClient::kName, "update");
            static_cast<Module2DProvider*>(self)->update(Module2DClient::Step::fromC(*step));
        });
        // clang-format on
    }

    static HaylenBytes getKernelEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Module2DClient::kName, "getKernel", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Module2DProvider*>(self)->getKernel()); });
    }

    static HaylenString getKernelProgramEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Module2DClient::kName, "getKernelProgram", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Module2DProvider*>(self)->getKernelProgram()); });
    }

    static void listOptionsEntry(void* self, HaylenSink options) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Module2DClient::kName, "listOptions", {}}, [&]() noexcept { static_cast<Module2DProvider*>(self)->listOptions(options); });
    }

    [[nodiscard]] static const HaylenParticles2DModule2DTable& getTable() noexcept {
        static constexpr HaylenParticles2DModule2DTable table{.update = &Module2DProvider::updateEntry, .getKernel = &Module2DProvider::getKernelEntry, .getKernelProgram = &Module2DProvider::getKernelProgramEntry, .listOptions = &Module2DProvider::listOptionsEntry};
        return table;
    }
};

} // namespace haylen::particles2d
