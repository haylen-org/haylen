// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `4a8bda215c8860895763d9596749e71083f0454d4761dd575f770df63e9e3a86`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/ComponentControlClient.hpp"
#include "haylen/ui/ComponentKindClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.ComponentKinds`, which calls the table of its provider. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`, and the kinds that replace a built-in kind of the same name while they live. A kind of a plugin or an app that takes the name of a built-in kind without replacing it answers that name, and the full name, such as `haylen.button`, always means the built-in kind or the one that replaces it.
class ComponentKindsClient final {
  public:
    // A kind of node that trees name now.
    struct KindEntry {
        static constexpr std::uint64_t kType = HAYLEN_UI_COMPONENT_KINDS_KIND_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.ComponentKinds.KindEntry";

        std::string_view name{};
        std::uint32_t type{};
        bool builtIn{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiComponentKindsKindEntry toC(const KindEntry& value) noexcept {
            HaylenUiComponentKindsKindEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.type = value.type;
            result.builtIn = value.builtIn;
            return result;
        }
        [[nodiscard]] static KindEntry fromC(const HaylenUiComponentKindsKindEntry& value) noexcept {
            KindEntry result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.type = value.type;
            result.builtIn = value.builtIn;
            result.next = value.header.next;
            return result;
        }
    };

    // What the nodes of a kind are: the type of their properties, the children they hold, the parts, style properties and variants that styles name, whether the focus reaches them and what makes them a control.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_UI_COMPONENT_KINDS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.ComponentKinds.Description";

        std::uint32_t type{};
        std::uint32_t childLimit{};
        std::span<const HaylenString> parts{};
        haylen::core::Variant styleProperties{};
        haylen::core::Variant styles{};
        bool focusable{};
        bool replaces{};
        ComponentControlClient control{};
        std::span<const HaylenString> events{};
        std::span<const HaylenString> playerProperties{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiComponentKindsDescription toC(const Description& value) {
            HaylenUiComponentKindsDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = value.type;
            result.childLimit = value.childLimit;
            result.parts = value.parts.data();
            result.partsCount = value.parts.size();
            result.styleProperties = haylen::core::ContractValues::toC(value.styleProperties);
            result.styles = haylen::core::ContractValues::toC(value.styles);
            result.focusable = value.focusable;
            result.replaces = value.replaces;
            result.control = value.control.getObject();
            result.events = value.events.data();
            result.eventsCount = value.events.size();
            result.playerProperties = value.playerProperties.data();
            result.playerPropertiesCount = value.playerProperties.size();
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenUiComponentKindsDescription& value) {
            Description result;
            result.type = value.type;
            result.childLimit = value.childLimit;
            result.parts = value.partsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.parts, value.partsCount);
            result.styleProperties = haylen::core::ContractValues::fromC(value.styleProperties);
            result.styles = haylen::core::ContractValues::fromC(value.styles);
            result.focusable = value.focusable;
            result.replaces = value.replaces;
            result.control = ComponentControlClient(value.control);
            result.events = value.eventsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.events, value.eventsCount);
            result.playerProperties = value.playerPropertiesCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.playerProperties, value.playerPropertiesCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.ComponentKinds";

    ComponentKindsClient() = default;
    explicit ComponentKindsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiComponentKindsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view kind, const ComponentKindsClient::Description& description, ComponentKindClient component, HaylenOwner owner) const {
        const HaylenUiComponentKindsDescription descriptionValue = ComponentKindsClient::Description::toC(description);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(kind), &descriptionValue, component.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle component) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, component, failure.getError());
        failure.check(code, kName, "remove");
    }

    void emit(HaylenInstance node, std::string_view event, const haylen::core::Variant& value) const {
        if (table->emit == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->emit(self, node, haylen::core::ContractValues::toC(event), haylen::core::ContractValues::toC(value), failure.getError());
        failure.check(code, kName, "emit");
    }

    void listKinds(HaylenSink kinds) const {
        if (table->listKinds == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The service lists no kinds.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listKinds(self, kinds, failure.getError());
        failure.check(code, kName, "listKinds");
    }

  private:
    const HaylenUiComponentKindsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
