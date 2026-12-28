// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e87b11f164cb798b9e2dbccd2f0f2adf37679449bc318866a92b7d1ba0bbf2c3`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/platform/EdgeInsets.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.SafeArea`, which calls the table of its provider. The safe area of the window, which the interface of the app keeps inside: the safe area of the screen around the app, or of its simulation, widened on each edge by what the native views of plugins reserve there, and the whole window while the app has no window to show. The engine provides it for every platform.
class SafeAreaClient final {
  public:
    // The insets of the safe area changed, such as when the device turned, the simulation of the safe area changed, the window attached or a native view reserved an edge.
    struct SafeAreaChanged {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SAFE_AREA_SAFE_AREA_CHANGED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.SafeArea.SafeAreaChanged";

        float left{};
        float top{};
        float right{};
        float bottom{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSafeAreaSafeAreaChanged toC(const SafeAreaChanged& value) noexcept {
            HaylenPlatformSafeAreaSafeAreaChanged result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            return result;
        }
        [[nodiscard]] static SafeAreaChanged fromC(const HaylenPlatformSafeAreaSafeAreaChanged& value) noexcept {
            SafeAreaChanged result;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "SafeAreaChanged";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenPlatformSafeAreaSafeAreaChanged*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromNumber(event.left);
                    break;
                case 1:
                    value = haylen::core::Variant::fromNumber(event.top);
                    break;
                case 2:
                    value = haylen::core::Variant::fromNumber(event.right);
                    break;
                case 3:
                    value = haylen::core::Variant::fromNumber(event.bottom);
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"SafeAreaChanged\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"SafeAreaChanged\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"SafeAreaChanged\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 4> properties{{
                haylen::core::TypesClient::Property::toC({.name = "left", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "top", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "right", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "bottom", .kind = haylen::core::TypesClient::Kind::Number, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const SafeAreaChanged& published, std::string_view channel) {
            HaylenPlatformSafeAreaSafeAreaChanged form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.platform.SafeArea";

    SafeAreaClient() = default;
    explicit SafeAreaClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSafeAreaTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] EdgeInsets getInsets() const noexcept {
        HaylenPlatformEdgeInsets result{};
        table->getInsets(self, &result);
        return EdgeInsets::fromC(result);
    }

  private:
    const HaylenPlatformSafeAreaTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
