// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `3d74055e5b92c949dad54734214c7d4c7191c2a1e039b8abc8bfa34805db83cc`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The base of an implementation of `haylen.particles3d.Module3D`, whose object fills the table of the contract with the functions of the class.
class Module3DProvider {
  public:
    virtual ~Module3DProvider() = default;

    Module3DProvider(const Module3DProvider&) = delete;
    Module3DProvider& operator=(const Module3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Module3DClient getClient() noexcept {
        return Module3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Module3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Module3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void update(const Module3DClient::Step& /*step*/) {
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
    Module3DProvider() = default;

  private:
    static HaylenResult updateEntry(void* self, const HaylenParticles3DModule3DStep* step, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Module3DClient::kName, "update", {{step == nullptr ? nullptr : &step->header, HAYLEN_PARTICLES3D_MODULE3D_STEP_TYPE, "haylen.particles3d.Module3D.Step"}}}, [&] {
            haylen::core::ContractChain::requireKnown(step->header.next, static_cast<Module3DProvider*>(self)->getKnownChains(), Module3DClient::kName, "update");
            static_cast<Module3DProvider*>(self)->update(Module3DClient::Step::fromC(*step));
        });
        // clang-format on
    }

    static HaylenBytes getKernelEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Module3DClient::kName, "getKernel", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Module3DProvider*>(self)->getKernel()); });
    }

    static HaylenString getKernelProgramEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Module3DClient::kName, "getKernelProgram", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<Module3DProvider*>(self)->getKernelProgram()); });
    }

    static void listOptionsEntry(void* self, HaylenSink options) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Module3DClient::kName, "listOptions", {}}, [&]() noexcept { static_cast<Module3DProvider*>(self)->listOptions(options); });
    }

    [[nodiscard]] static const HaylenParticles3DModule3DTable& getTable() noexcept {
        static constexpr HaylenParticles3DModule3DTable table{.update = &Module3DProvider::updateEntry, .getKernel = &Module3DProvider::getKernelEntry, .getKernelProgram = &Module3DProvider::getKernelProgramEntry, .listOptions = &Module3DProvider::listOptionsEntry};
        return table;
    }
};

} // namespace haylen::particles3d
