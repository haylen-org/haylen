// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `443fc5364a102fe8ec4a4c86e6552e85815649610dc652a101ef40697c3508b8`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/test/CanvasClient.hpp"
#include "haylen/test/CommissionsClient.hpp"
#include "haylen/test/PainterClient.hpp"

namespace haylen::test {

// The base of an implementation of `haylen.test.Commissions`, whose object fills the table of the contract with the functions of the class.
class CommissionsProvider {
  public:
    virtual ~CommissionsProvider() = default;

    CommissionsProvider(const CommissionsProvider&) = delete;
    CommissionsProvider& operator=(const CommissionsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CommissionsClient getClient() noexcept {
        return CommissionsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CommissionsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CommissionsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void commission(PainterClient painter, CanvasClient canvas, const CommissionsClient::Order& order, HaylenCallback finished) = 0;

  protected:
    CommissionsProvider() = default;

  private:
    static HaylenResult commissionEntry(void* self, HaylenObject painter, HaylenObject canvas, const HaylenTestCommissionsOrder* order, HaylenCallback finished, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, CommissionsClient::kName, "commission", {{order == nullptr ? nullptr : &order->header, HAYLEN_TEST_COMMISSIONS_ORDER_TYPE, "haylen.test.Commissions.Order"}}}, [&]() noexcept {
            haylen::core::ContractArguments::release<CanvasClient>(canvas);
            if (order != nullptr && order->header.type == HAYLEN_TEST_COMMISSIONS_ORDER_TYPE) {
                haylen::core::ContractArguments::release(order->progressed);
                static_cast<CommissionsProvider*>(self)->releaseChain(order->header.next);
            }
            haylen::core::ContractArguments::release(finished);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(order->header.next, static_cast<CommissionsProvider*>(self)->getKnownChains(), CommissionsClient::kName, "commission");
            haylen::core::ContractArguments::require(painter, CommissionsClient::kName, "commission", "painter");
            haylen::core::ContractArguments::requireWhole<CanvasClient>(canvas, CommissionsClient::kName, "commission", "canvas");
            const auto orderValue = CommissionsClient::Order::fromC(*order);
            handed.pass();
            static_cast<CommissionsProvider*>(self)->commission(PainterClient(painter), CanvasClient(canvas), orderValue, finished);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenTestCommissionsTable& getTable() noexcept {
        static constexpr HaylenTestCommissionsTable table{.commission = &CommissionsProvider::commissionEntry};
        return table;
    }
};

} // namespace haylen::test
