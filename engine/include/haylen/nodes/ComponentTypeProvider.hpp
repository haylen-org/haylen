// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `cd4f69fd7f5140d5565994713fa3a63e5e8193ab0a8a459984a54069499cc9a9`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.ComponentType`, whose object fills the table of the contract with the functions of the class.
class ComponentTypeProvider {
  public:
    virtual ~ComponentTypeProvider() = default;

    ComponentTypeProvider(const ComponentTypeProvider&) = delete;
    ComponentTypeProvider& operator=(const ComponentTypeProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ComponentTypeClient getClient() noexcept {
        return ComponentTypeClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ComponentTypeProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ComponentTypeProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenInstance create(const ComponentTypeClient::Component& options) = 0;
    virtual void destroy(HaylenInstance component) noexcept = 0;
    virtual void run(Phase phase, const ComponentTypeClient::Batch& batch) = 0;
    [[nodiscard]] virtual bool isAnimating(std::span<const HaylenInstance> components) noexcept = 0;

  protected:
    ComponentTypeProvider() = default;

  private:
    static HaylenResult createEntry(void* self, const HaylenNodesComponentTypeComponent* options, HaylenInstance* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypeClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_NODES_COMPONENT_TYPE_COMPONENT_TYPE, "haylen.nodes.ComponentType.Component"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<ComponentTypeProvider*>(self)->getKnownChains(), ComponentTypeClient::kName, "create");
            *result = static_cast<ComponentTypeProvider*>(self)->create(ComponentTypeClient::Component::fromC(*options));
        });
        // clang-format on
    }

    static void destroyEntry(void* self, HaylenInstance component) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ComponentTypeClient::kName, "destroy", {}}, [&]() noexcept { static_cast<ComponentTypeProvider*>(self)->destroy(component); });
    }

    static HaylenResult runEntry(void* self, uint32_t phase, const HaylenNodesComponentTypeBatch* batch, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypeClient::kName, "run", {{batch == nullptr ? nullptr : &batch->header, HAYLEN_NODES_COMPONENT_TYPE_BATCH_TYPE, "haylen.nodes.ComponentType.Batch"}}}, [&] {
            haylen::core::ContractChain::requireKnown(batch->header.next, static_cast<ComponentTypeProvider*>(self)->getKnownChains(), ComponentTypeClient::kName, "run");
            static_cast<ComponentTypeProvider*>(self)->run(static_cast<Phase>(phase), ComponentTypeClient::Batch::fromC(*batch));
        });
        // clang-format on
    }

    static bool isAnimatingEntry(void* self, const HaylenInstance* components, size_t componentsCount) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, ComponentTypeClient::kName, "isAnimating", {}}, [&]() noexcept { return static_cast<ComponentTypeProvider*>(self)->isAnimating(componentsCount == 0 ? std::span<const HaylenInstance>() : std::span<const HaylenInstance>(components, componentsCount)); });
    }

    [[nodiscard]] static const HaylenNodesComponentTypeTable& getTable() noexcept {
        static constexpr HaylenNodesComponentTypeTable table{.create = &ComponentTypeProvider::createEntry, .destroy = &ComponentTypeProvider::destroyEntry, .run = &ComponentTypeProvider::runEntry, .isAnimating = &ComponentTypeProvider::isAnimatingEntry};
        return table;
    }
};

} // namespace haylen::nodes
