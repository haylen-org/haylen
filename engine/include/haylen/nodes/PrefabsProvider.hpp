// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `13054be7c05f35a3dcba4cb2ab3c1d775a3e371915db60aaa1e38106cb8fe09d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/nodes/PrefabsClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.Prefabs`, whose object fills the table of the contract with the functions of the class.
class PrefabsProvider {
  public:
    virtual ~PrefabsProvider() = default;

    PrefabsProvider(const PrefabsProvider&) = delete;
    PrefabsProvider& operator=(const PrefabsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PrefabsClient getClient() noexcept {
        return PrefabsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PrefabsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PrefabsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PrefabsClient getInner() const noexcept {
        return PrefabsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual std::uint64_t instantiate(std::uint64_t tree, const PrefabsClient::Instance& instance) = 0;
    [[nodiscard]] virtual HaylenHandle instantiateAsync(std::uint64_t tree, const PrefabsClient::Instance& instance, HaylenOwner owner, HaylenCallback built) = 0;
    virtual void cancel(HaylenHandle build) = 0;

  protected:
    PrefabsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult instantiateEntry(void* self, uint64_t tree, const HaylenNodesPrefabsInstance* instance, uint64_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabsClient::kName, "instantiate", {{instance == nullptr ? nullptr : &instance->header, HAYLEN_NODES_PREFABS_INSTANCE_TYPE, "haylen.nodes.Prefabs.Instance"}}}, [&]() noexcept {
            if (instance != nullptr && instance->header.type == HAYLEN_NODES_PREFABS_INSTANCE_TYPE) {
                haylen::core::ContractArguments::release(instance->missing);
                static_cast<PrefabsProvider*>(self)->releaseChain(instance->header.next);
            }
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(instance->header.next, static_cast<PrefabsProvider*>(self)->getKnownChains(), PrefabsClient::kName, "instantiate");
            const auto instanceValue = PrefabsClient::Instance::fromC(*instance);
            handed.pass();
            *result = static_cast<PrefabsProvider*>(self)->instantiate(tree, instanceValue);
        });
        // clang-format on
    }

    static HaylenResult instantiateAsyncEntry(void* self, uint64_t tree, const HaylenNodesPrefabsInstance* instance, HaylenOwner owner, HaylenCallback built, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabsClient::kName, "instantiateAsync", {{instance == nullptr ? nullptr : &instance->header, HAYLEN_NODES_PREFABS_INSTANCE_TYPE, "haylen.nodes.Prefabs.Instance"}}}, [&]() noexcept {
            if (instance != nullptr && instance->header.type == HAYLEN_NODES_PREFABS_INSTANCE_TYPE) {
                haylen::core::ContractArguments::release(instance->missing);
                static_cast<PrefabsProvider*>(self)->releaseChain(instance->header.next);
            }
            haylen::core::ContractArguments::release(built);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(instance->header.next, static_cast<PrefabsProvider*>(self)->getKnownChains(), PrefabsClient::kName, "instantiateAsync");
            const auto instanceValue = PrefabsClient::Instance::fromC(*instance);
            handed.pass();
            *result = static_cast<PrefabsProvider*>(self)->instantiateAsync(tree, instanceValue, owner, built);
        });
        // clang-format on
    }

    static HaylenResult cancelEntry(void* self, HaylenHandle build, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PrefabsClient::kName, "cancel", {}}, [&] { static_cast<PrefabsProvider*>(self)->cancel(build); });
    }

    [[nodiscard]] static const HaylenNodesPrefabsTable& getTable() noexcept {
        static constexpr HaylenNodesPrefabsTable table{.instantiate = &PrefabsProvider::instantiateEntry, .instantiateAsync = &PrefabsProvider::instantiateAsyncEntry, .cancel = &PrefabsProvider::cancelEntry};
        return table;
    }
};

} // namespace haylen::nodes
