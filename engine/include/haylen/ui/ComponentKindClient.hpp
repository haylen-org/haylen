// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `7130520efcee21926debb71081e7507a2fab02ef4b9110b7dc1ad1c131f19e1b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/ComponentChildrenClient.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.ComponentKind`, which calls the table of its provider. A kind of node that a plugin adds to the UI, such as a gauge, a waveform or a container that lays its children out in a way of its own, whose nodes lay out and paint with the nodes of the built-in kinds. Each node holds an object of the registered type of the kind, which the kind makes and destroys, and whose properties the trees of the GUIs set through the accessors of the type. The object of the kind stays usable until it destroyed the last node it made.
class ComponentKindClient final {
  public:
    // What the UI tells of a node that a kind makes.
    struct Node {
        static constexpr std::uint64_t kType = HAYLEN_UI_COMPONENT_KIND_NODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.ComponentKind.Node";

        std::string_view kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiComponentKindNode toC(const Node& value) noexcept {
            HaylenUiComponentKindNode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = haylen::core::ContractValues::toC(value.kind);
            return result;
        }
        [[nodiscard]] static Node fromC(const HaylenUiComponentKindNode& value) noexcept {
            Node result;
            result.kind = haylen::core::ContractValues::fromC(value.kind);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.ComponentKind";

    ComponentKindClient() = default;
    explicit ComponentKindClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiComponentKindTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->create == nullptr) {
            return "the function \"create\"";
        }
        if (table->paint == nullptr) {
            return "the function \"paint\"";
        }
        return {};
    }

    [[nodiscard]] HaylenInstance create(const ComponentKindClient::Node& options) const {
        const HaylenUiComponentKindNode optionsValue = ComponentKindClient::Node::toC(options);
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void destroy(HaylenInstance node) const noexcept {
        if (table->destroy == nullptr) {
            return;
        }
        table->destroy(self, node);
    }

    [[nodiscard]] haylen::math::Vec2 measure(HaylenInstance node, haylen::math::Vec2 available, ComponentChildrenClient children) const {
        if (table->measure == nullptr) {
            return {};
        }
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->measure(self, node, haylen::core::ContractValues::toC(available), children.getObject(), &result, failure.getError());
        failure.check(code, kName, "measure");
        return haylen::core::ContractValues::fromC(result);
    }

    void arrange(HaylenInstance node, haylen::math::Rect2D bounds, ComponentChildrenClient children) const {
        if (table->arrange == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->arrange(self, node, haylen::core::ContractValues::toC(bounds), children.getObject(), failure.getError());
        failure.check(code, kName, "arrange");
    }

    void paint(HaylenInstance node, PainterClient painter, haylen::math::Rect2D bounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->paint(self, node, painter.getObject(), haylen::core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "paint");
    }

  private:
    const HaylenUiComponentKindTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
