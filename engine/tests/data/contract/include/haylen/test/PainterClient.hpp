// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `118cdf49cfbaa72db4790141b1ffbde511e3150aa6286485b14a78cfa0325d4f`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTest.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::test {

// The client of the interface `haylen.test.Painter`, which calls the table of its provider. Paints strokes for the registry of painters, which a plugin implements and adds under an owner.
class PainterClient final {
  public:
    // How paint shines once it is dry.
    enum class Finish : std::uint32_t {
        Matte,
        Gloss,
    };

    // A stroke of a painter.
    struct Stroke {
        float width{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTestPainterStroke toC(const Stroke& value) noexcept {
            HaylenTestPainterStroke result{};
            result.header.type = HAYLEN_TEST_PAINTER_STROKE_TYPE;
            result.header.next = value.next;
            result.width = value.width;
            return result;
        }
        [[nodiscard]] static Stroke fromC(const HaylenTestPainterStroke& value) noexcept {
            Stroke result;
            result.width = value.width;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.test.Painter";

    PainterClient() = default;
    explicit PainterClient(HaylenObject object) noexcept : table(static_cast<const HaylenTestPainterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->paint == nullptr) {
            return "the function \"paint\"";
        }
        if (table->drawOutline == nullptr && table->fillArea == nullptr) {
            return "one of the functions \"drawOutline\" and \"fillArea\"";
        }
        if ((table->save == nullptr) != (table->restore == nullptr)) {
            return "all of the functions \"save\" and \"restore\" or none of them";
        }
        return {};
    }

    [[nodiscard]] std::uint32_t paint(std::uint32_t strokes) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paint(self, strokes, &result, failure.getError());
        failure.check(code, kName, "paint");
        return result;
    }

    void drawOutline() const noexcept {
        if (table->drawOutline == nullptr) {
            return;
        }
        table->drawOutline(self);
    }

    void fillArea() const noexcept {
        if (table->fillArea == nullptr) {
            return;
        }
        table->fillArea(self);
    }

    [[nodiscard]] bool isWet() const noexcept {
        if (table->isWet == nullptr) {
            return false;
        }
        return table->isWet(self);
    }

    [[nodiscard]] float getThinning() const noexcept {
        if (table->getThinning == nullptr) {
            return 1.0F;
        }
        return table->getThinning(self);
    }

    [[nodiscard]] PainterClient::Finish getFinish() const noexcept {
        if (table->getFinish == nullptr) {
            return PainterClient::Finish::Gloss;
        }
        return static_cast<PainterClient::Finish>(table->getFinish(self));
    }

    void save(HaylenSink strokes) const noexcept {
        if (table->save == nullptr) {
            return;
        }
        table->save(self, strokes);
    }

    void restore(std::uint32_t strokes) const {
        if (table->restore == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restore(self, strokes, failure.getError());
        failure.check(code, kName, "restore");
    }

    void dry(HaylenCallback done) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(done);
        });
        // clang-format on
        if (table->dry == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The painter dries no paint.");
        }
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->dry(self, done, failure.getError());
        failure.check(code, kName, "dry");
    }

  private:
    const HaylenTestPainterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test

namespace haylen::core {

template <> struct EnumNames<haylen::test::PainterClient::Finish> : EnumTable<haylen::test::PainterClient::Finish> {
    static constexpr std::array<Entry, 2> kNames{{{"matte", Value::Matte}, {"gloss", Value::Gloss}}};
};

} // namespace haylen::core
