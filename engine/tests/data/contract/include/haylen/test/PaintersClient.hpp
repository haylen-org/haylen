// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `01e9e6dd0c964d1edd9a8d54e03d9601a7c42e3533ce7d186b0bdbab3dd7d40e`.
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
    // The painters painted, which every listener of the type hears.
    struct Painted {
        std::int64_t strokes{};
        std::uint32_t painters{};
        std::string_view label{};
        double ratio{};
        bool complete{};
        math::Vec2 position{};
        math::Color tint{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTestPaintersPainted toC(const Painted& value) noexcept {
            HaylenTestPaintersPainted result{};
            result.header.type = HAYLEN_TEST_PAINTERS_PAINTED_TYPE;
            result.header.next = value.next;
            result.strokes = value.strokes;
            result.painters = value.painters;
            result.label = core::ContractValues::toC(value.label);
            result.ratio = value.ratio;
            result.complete = value.complete;
            result.position = core::ContractValues::toC(value.position);
            result.tint = core::ContractValues::toC(value.tint);
            return result;
        }
        [[nodiscard]] static Painted fromC(const HaylenTestPaintersPainted& value) noexcept {
            Painted result;
            result.strokes = value.strokes;
            result.painters = value.painters;
            result.label = core::ContractValues::fromC(value.label);
            result.ratio = value.ratio;
            result.complete = value.complete;
            result.position = core::ContractValues::fromC(value.position);
            result.tint = core::ContractValues::fromC(value.tint);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "Painted";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenTestPaintersPainted*>(target.pointer);
                switch (property) {
                case 0:
                    value = core::Variant::fromInteger(static_cast<std::int64_t>(event.strokes));
                    break;
                case 1:
                    value = core::Variant::fromInteger(static_cast<std::int64_t>(event.painters));
                    break;
                case 2:
                    value = core::Variant::fromString(std::string(core::ContractValues::fromC(event.label)));
                    break;
                case 3:
                    value = core::Variant::fromNumber(event.ratio);
                    break;
                case 4:
                    value = core::Variant::fromBool(event.complete);
                    break;
                case 5:
                    value = core::Variant::fromVec2(core::ContractValues::fromC(event.position));
                    break;
                case 6:
                    value = core::Variant::fromColor(core::ContractValues::fromC(event.tint));
                    break;
                default:
                    throw core::ContractError(HAYLEN_RESULT_INVALID, "The event \"Painted\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const core::Variant&) override {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"Painted\" are read-only.");
            }
            [[nodiscard]] const core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The event \"Painted\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 7> properties{{
                core::TypesClient::Property::toC({.name = "strokes", .kind = core::TypesClient::Kind::Integer, .access = core::TypesClient::Access::ReadOnly}),
                core::TypesClient::Property::toC({.name = "painters", .kind = core::TypesClient::Kind::Integer, .access = core::TypesClient::Access::ReadOnly}),
                core::TypesClient::Property::toC({.name = "label", .kind = core::TypesClient::Kind::String, .access = core::TypesClient::Access::ReadOnly}),
                core::TypesClient::Property::toC({.name = "ratio", .kind = core::TypesClient::Kind::Number, .access = core::TypesClient::Access::ReadOnly}),
                core::TypesClient::Property::toC({.name = "complete", .kind = core::TypesClient::Kind::Bool, .access = core::TypesClient::Access::ReadOnly}),
                core::TypesClient::Property::toC({.name = "position", .kind = core::TypesClient::Kind::Vec2, .access = core::TypesClient::Access::ReadOnly}),
                core::TypesClient::Property::toC({.name = "tint", .kind = core::TypesClient::Kind::Color, .access = core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const core::EventsClient& events, std::uint32_t type, const Painted& published, std::string_view channel) {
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

    [[nodiscard]] HaylenHandle add(PainterClient painter, HaylenOwner owner) const {
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, painter.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle painter) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, painter, failure.getError());
        failure.check(code, kName, "remove");
    }

    [[nodiscard]] std::uint32_t paintAll(std::uint32_t strokes, std::string_view label) const {
        uint32_t result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->paintAll(self, strokes, core::ContractValues::toC(label), &result, failure.getError());
        failure.check(code, kName, "paintAll");
        return result;
    }

  private:
    const HaylenTestPaintersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::test
