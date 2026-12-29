// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `3df1f0a62da6e93b0dcfdf097b67f0e87f4cb67a52e6ce131f290e8edc6d0277`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTest.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/test/CanvasClient.hpp"
#include "haylen/test/PainterClient.hpp"

namespace haylen::test {

// The client of the service `haylen.test.Commissions`, which calls the table of its provider. Takes commissions of paintings, whose calls hand over a canvas and callbacks, one of them inside a struct.
class CommissionsClient final {
  public:
    // What the callbacks of a commission receive.
    struct Finished {
        static constexpr std::uint64_t kType = HAYLEN_TEST_COMMISSIONS_FINISHED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.test.Commissions.Finished";

        std::uint32_t strokes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTestCommissionsFinished toC(const Finished& value) noexcept {
            HaylenTestCommissionsFinished result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.strokes = value.strokes;
            return result;
        }
        [[nodiscard]] static Finished fromC(const HaylenTestCommissionsFinished& value) noexcept {
            Finished result;
            result.strokes = value.strokes;
            result.next = value.header.next;
            return result;
        }
    };

    // What to paint.
    struct Order {
        static constexpr std::uint64_t kType = HAYLEN_TEST_COMMISSIONS_ORDER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.test.Commissions.Order";

        std::uint32_t strokes{};
        HaylenCallback progressed{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTestCommissionsOrder toC(const Order& value) noexcept {
            HaylenTestCommissionsOrder result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.strokes = value.strokes;
            result.progressed = value.progressed;
            return result;
        }
        [[nodiscard]] static Order fromC(const HaylenTestCommissionsOrder& value) noexcept {
            Order result;
            result.strokes = value.strokes;
            result.progressed = value.progressed;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.test.Commissions";
    static constexpr std::string_view kAbsent = "No painter of the tests takes commissions.";

    CommissionsClient() = default;
    explicit CommissionsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTestCommissionsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void commission(PainterClient painter, CanvasClient canvas, const CommissionsClient::Order& order, HaylenCallback finished) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<CanvasClient>(canvas.getObject());
            haylen::core::ContractArguments::release(order.progressed);
            haylen::core::ContractArguments::release(finished);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenTestCommissionsOrder orderValue = CommissionsClient::Order::toC(order);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->commission(self, painter.getObject(), canvas.getObject(), &orderValue, finished, failure.getError());
        failure.check(code, kName, "commission");
    }

    [[nodiscard]] bool isOpen() const noexcept {
        if (table == nullptr) {
            return {};
        }
        if (table->isOpen == nullptr) {
            return true;
        }
        return table->isOpen(self);
    }

    [[nodiscard]] haylen::core::Variant getPrice(std::uint32_t strokes) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        if (table->getPrice == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The painter names no price.");
        }
        HaylenVariant result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPrice(self, strokes, &result, failure.getError());
        failure.check(code, kName, "getPrice");
        return haylen::core::ContractValues::fromC(result);
    }

    void cancel(HaylenCallback cancelled) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(cancelled);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        if (table->cancel == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->cancel(self, cancelled, failure.getError());
        failure.check(code, kName, "cancel");
    }

  private:
    const HaylenTestCommissionsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test
