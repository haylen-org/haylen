// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `3bf23f984a6edcc15c594ba1a09a33af908bfa8136a1e423039345f07a75f5bc`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenTest.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/test/PainterClient.hpp"

namespace haylen::test {

// The client of the service `haylen.test.Painters`, which calls the table of its provider. The registry of painters, which asks every painter to paint and publishes how much they painted.
class PaintersClient final {
  public:
    // The most strokes that a painter painted.
    struct Record {
        static constexpr std::uint64_t kType = HAYLEN_TEST_PAINTERS_RECORD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.test.Painters.Record";

        PainterClient painter{};
        std::uint32_t strokes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTestPaintersRecord toC(const Record& value) noexcept {
            HaylenTestPaintersRecord result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.painter = value.painter.getObject();
            result.strokes = value.strokes;
            return result;
        }
        [[nodiscard]] static Record fromC(const HaylenTestPaintersRecord& value) noexcept {
            Record result;
            result.painter = PainterClient(value.painter);
            result.strokes = value.strokes;
            result.next = value.header.next;
            return result;
        }
    };

    // The painters painted, which every listener of the type hears.
    struct Painted {
        static constexpr std::uint64_t kType = HAYLEN_TEST_PAINTERS_PAINTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.test.Painters.Painted";

        std::int64_t strokes{};
        std::uint32_t painters{};
        std::string_view label{};
        double ratio{};
        bool complete{};
        haylen::math::Vec2 position{};
        haylen::math::Color tint{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTestPaintersPainted toC(const Painted& value) noexcept {
            HaylenTestPaintersPainted result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.strokes = value.strokes;
            result.painters = value.painters;
            result.label = haylen::core::ContractValues::toC(value.label);
            result.ratio = value.ratio;
            result.complete = value.complete;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.tint = haylen::core::ContractValues::toC(value.tint);
            return result;
        }
        [[nodiscard]] static Painted fromC(const HaylenTestPaintersPainted& value) noexcept {
            Painted result;
            result.strokes = value.strokes;
            result.painters = value.painters;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.ratio = value.ratio;
            result.complete = value.complete;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.tint = haylen::core::ContractValues::fromC(value.tint);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "Painted";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenTestPaintersPainted*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.strokes));
                    break;
                case 1:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.painters));
                    break;
                case 2:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.label)));
                    break;
                case 3:
                    value = haylen::core::Variant::fromNumber(event.ratio);
                    break;
                case 4:
                    value = haylen::core::Variant::fromBool(event.complete);
                    break;
                case 5:
                    value = haylen::core::Variant::fromVec2(haylen::core::ContractValues::fromC(event.position));
                    break;
                case 6:
                    value = haylen::core::Variant::fromColor(haylen::core::ContractValues::fromC(event.tint));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"Painted\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"Painted\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"Painted\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 7> properties{{
                haylen::core::TypesClient::Property::toC({.name = "strokes", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "painters", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "label", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "ratio", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "complete", .kind = haylen::core::TypesClient::Kind::Boolean, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "position", .kind = haylen::core::TypesClient::Kind::Vec2, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "tint", .kind = haylen::core::TypesClient::Kind::Color, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const Painted& published, std::string_view channel) {
            HaylenTestPaintersPainted form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.test.Painters";

    PaintersClient() = default;
    explicit PaintersClient(HaylenObject object) noexcept : table(static_cast<const HaylenTestPaintersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] PaintersClient::Record getRecord() const {
        HaylenTestPaintersRecord result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getRecord(self, &result, failure.getError());
        failure.check(code, kName, "getRecord");
        failure.requireWhole<PainterClient>(result.painter, kName, "getRecord", "painter");
        return PaintersClient::Record::fromC(result);
    }

    HaylenHandle add(PainterClient painter, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, painter.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle painter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, painter, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] std::uint32_t paintAll(std::uint32_t strokes, std::string_view label) const {
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paintAll(self, strokes, haylen::core::ContractValues::toC(label), &result, failure.getError());
        failure.check(code, kName, "paintAll");
        return result;
    }

  private:
    const HaylenTestPaintersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test
