// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `2d2625ce9559712875f6f65c41cff3f3551610bb4bb208ab11cb9d6e97aec2c6`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.BehaviorOperation3D`, whose object fills the table of the contract with the functions of the class.
class BehaviorOperation3DProvider {
  public:
    virtual ~BehaviorOperation3DProvider() = default;

    BehaviorOperation3DProvider(const BehaviorOperation3DProvider&) = delete;
    BehaviorOperation3DProvider& operator=(const BehaviorOperation3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BehaviorOperation3DClient getClient() noexcept {
        return BehaviorOperation3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BehaviorOperation3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BehaviorOperation3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual BehaviorOperation3DClient::Node create(HaylenSink sockets, const BehaviorOperation3DClient::Options& options) = 0;
    virtual void evaluate(std::uint64_t /*node*/, BehaviorCall3DClient /*call*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The operation computes no outputs of a node without entries and without a trigger.");
    }
    virtual void activate(std::uint64_t /*node*/, BehaviorCall3DClient /*call*/, const BehaviorOperation3DClient::Activation& /*activation*/) {
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The operation runs no node that a flow or a trigger activates.");
    }
    virtual void destroy(std::uint64_t /*node*/) noexcept {}

  protected:
    BehaviorOperation3DProvider() = default;

  private:
    static HaylenResult createEntry(void* self, HaylenSink sockets, const HaylenGraphics3DBehaviorOperation3DOptions* options, HaylenGraphics3DBehaviorOperation3DNode* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorOperation3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_OPTIONS_TYPE, "haylen.graphics3d.BehaviorOperation3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<BehaviorOperation3DProvider*>(self)->getKnownChains(), BehaviorOperation3DClient::kName, "create");
            *result = BehaviorOperation3DClient::Node::toC(static_cast<BehaviorOperation3DProvider*>(self)->create(sockets, BehaviorOperation3DClient::Options::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult evaluateEntry(void* self, uint64_t node, HaylenObject call, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorOperation3DClient::kName, "evaluate", {}}, [&] {
            haylen::core::ContractArguments::require(call, BehaviorOperation3DClient::kName, "evaluate", "call");
            static_cast<BehaviorOperation3DProvider*>(self)->evaluate(node, BehaviorCall3DClient(call));
        });
        // clang-format on
    }

    static HaylenResult activateEntry(void* self, uint64_t node, HaylenObject call, const HaylenGraphics3DBehaviorOperation3DActivation* activation, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorOperation3DClient::kName, "activate", {{activation == nullptr ? nullptr : &activation->header, HAYLEN_GRAPHICS3D_BEHAVIOR_OPERATION3D_ACTIVATION_TYPE, "haylen.graphics3d.BehaviorOperation3D.Activation"}}}, [&] {
            haylen::core::ContractChain::requireKnown(activation->header.next, static_cast<BehaviorOperation3DProvider*>(self)->getKnownChains(), BehaviorOperation3DClient::kName, "activate");
            haylen::core::ContractArguments::require(call, BehaviorOperation3DClient::kName, "activate", "call");
            static_cast<BehaviorOperation3DProvider*>(self)->activate(node, BehaviorCall3DClient(call), BehaviorOperation3DClient::Activation::fromC(*activation));
        });
        // clang-format on
    }

    static void destroyEntry(void* self, uint64_t node) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BehaviorOperation3DClient::kName, "destroy", {}}, [&]() noexcept { static_cast<BehaviorOperation3DProvider*>(self)->destroy(node); });
    }

    [[nodiscard]] static const HaylenGraphics3DBehaviorOperation3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DBehaviorOperation3DTable table{.create = &BehaviorOperation3DProvider::createEntry, .evaluate = &BehaviorOperation3DProvider::evaluateEntry, .activate = &BehaviorOperation3DProvider::activateEntry, .destroy = &BehaviorOperation3DProvider::destroyEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
