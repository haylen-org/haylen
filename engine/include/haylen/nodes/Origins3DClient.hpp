// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `86dad773c536f80e5984bd8e884019bb338f6716223eba9bdb4d6ee8a5cc4437`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::nodes {

// The client of the service `haylen.nodes.Origins3D`, which calls the table of its provider. The origins of the trees of 3D nodes of the worlds of the engine: the point of the world in 64 bits that the zero of each tree stands for, which moves near the camera of a world of many kilometers together with the nodes, the bodies, the meshes and the sounds, so nothing shakes far from zero. A tree is named by its key, the property `tree` of the registered type `Node3D`.
class Origins3DClient final {
  public:
    // The origin of a tree of 3D nodes moved. The nodes, the physics world, the render world, the sounds of the nodes and the listener stand at their new positions already, so a listener moves the positions that it keeps itself, such as the camera of a view, an emitter or a target, by taking the offset away from them.
    struct OriginShifted {
        static constexpr std::uint64_t kType = HAYLEN_NODES_ORIGINS3D_ORIGIN_SHIFTED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.nodes.Origins3D.OriginShifted";

        std::uint64_t tree{};
        std::uint32_t world{};
        haylen::math::DVec3 origin{};
        haylen::math::DVec3 offset{};
        bool restored{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNodesOrigins3DOriginShifted toC(const OriginShifted& value) noexcept {
            HaylenNodesOrigins3DOriginShifted result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.tree = value.tree;
            result.world = value.world;
            result.origin = haylen::core::ContractValues::toC(value.origin);
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.restored = value.restored;
            return result;
        }
        [[nodiscard]] static OriginShifted fromC(const HaylenNodesOrigins3DOriginShifted& value) noexcept {
            OriginShifted result;
            result.tree = value.tree;
            result.world = value.world;
            result.origin = haylen::core::ContractValues::fromC(value.origin);
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.restored = value.restored;
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "OriginShifted";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenNodesOrigins3DOriginShifted*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.tree));
                    break;
                case 1:
                    value = haylen::core::Variant::fromInteger(static_cast<std::int64_t>(event.world));
                    break;
                case 2:
                    value = haylen::core::Variant::fromDVec3(haylen::core::ContractValues::fromC(event.origin));
                    break;
                case 3:
                    value = haylen::core::Variant::fromDVec3(haylen::core::ContractValues::fromC(event.offset));
                    break;
                case 4:
                    value = haylen::core::Variant::fromBool(event.restored);
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"OriginShifted\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"OriginShifted\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"OriginShifted\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 5> properties{{
                haylen::core::TypesClient::Property::toC({.name = "tree", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "world", .kind = haylen::core::TypesClient::Kind::Integer, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "origin", .kind = haylen::core::TypesClient::Kind::Dvec3, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "offset", .kind = haylen::core::TypesClient::Kind::Dvec3, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "restored", .kind = haylen::core::TypesClient::Kind::Boolean, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const OriginShifted& published, std::string_view channel) {
            HaylenNodesOrigins3DOriginShifted form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.nodes.Origins3D";

    Origins3DClient() = default;
    explicit Origins3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenNodesOrigins3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] haylen::math::DVec3 getOrigin(std::uint64_t tree) const {
        HaylenDVec3 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getOrigin(self, tree, &result, failure.getError());
        failure.check(code, kName, "getOrigin");
        return haylen::core::ContractValues::fromC(result);
    }

    void shift(std::uint64_t tree, haylen::math::DVec3 offset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->shift(self, tree, haylen::core::ContractValues::toC(offset), failure.getError());
        failure.check(code, kName, "shift");
    }

    void follow(std::uint64_t tree, std::uint64_t node, float distance, float step) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->follow(self, tree, node, distance, step, failure.getError());
        failure.check(code, kName, "follow");
    }

    void unfollow(std::uint64_t tree) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unfollow(self, tree, failure.getError());
        failure.check(code, kName, "unfollow");
    }

  private:
    const HaylenNodesOrigins3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::nodes
