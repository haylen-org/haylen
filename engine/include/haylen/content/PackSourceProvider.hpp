// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `03cdf40ac4f8ceab5af266559374a0e0fe4f4296952af7e2f5f66a22e0e40966`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/content/PackSourceClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The base of an implementation of `haylen.content.PackSource`, whose object fills the table of the contract with the functions of the class.
class PackSourceProvider {
  public:
    virtual ~PackSourceProvider() = default;

    PackSourceProvider(const PackSourceProvider&) = delete;
    PackSourceProvider& operator=(const PackSourceProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PackSourceClient getClient() noexcept {
        return PackSourceClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PackSourceProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PackSourceProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void acquire(std::string_view pack, HaylenCallback events) = 0;
    virtual void release() noexcept = 0;

  protected:
    PackSourceProvider() = default;

  private:
    static HaylenResult acquireEntry(void* self, HaylenString pack, HaylenCallback events, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PackSourceClient::kName, "acquire", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(events);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<PackSourceProvider*>(self)->acquire(haylen::core::ContractValues::fromC(pack), events);
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<PackSourceProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenContentPackSourceTable& getTable() noexcept {
        static constexpr HaylenContentPackSourceTable table{.acquire = &PackSourceProvider::acquireEntry, .release = &PackSourceProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::content
