// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `c7a0e16f31d5aa85bab376a203c6c8a4cd0ac6e2591e38fa938d8e055e8311d8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.ComponentKind`, which calls the table of its provider. A kind of node that a plugin adds to the UI, such as a gauge or a waveform, whose nodes lay out and paint with the nodes of the built-in kinds. Each node holds an object of the registered type of the kind, which the kind makes and destroys, and whose properties the trees of the GUIs set through the accessors of the type. The object of the kind stays usable until it destroyed the last node it made.
class ComponentKindClient final {
  public:
    // What the UI tells of a node that a kind makes.
    struct Node {
        std::string_view kind{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiComponentKindNode toC(const Node& value) noexcept {
            HaylenUiComponentKindNode result{};
            result.header.type = HAYLEN_UI_COMPONENT_KIND_NODE_TYPE;
            result.header.next = value.next;
            result.kind = core::ContractValues::toC(value.kind);
            return result;
        }
        [[nodiscard]] static Node fromC(const HaylenUiComponentKindNode& value) noexcept {
            Node result;
            result.kind = core::ContractValues::fromC(value.kind);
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

    [[nodiscard]] HaylenInstance create(const ComponentKindClient::Node& options) const {
        const HaylenUiComponentKindNode optionsValue = ComponentKindClient::Node::toC(options);
        HaylenInstance result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void destroy(HaylenInstance node) const noexcept {
        table->destroy(self, node);
    }

    [[nodiscard]] math::Vec2 measure(HaylenInstance node, math::Vec2 available) const {
        HaylenVec2 result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->measure(self, node, core::ContractValues::toC(available), &result, failure.getError());
        failure.check(code, kName, "measure");
        return core::ContractValues::fromC(result);
    }

    void arrange(HaylenInstance node, math::Rect2D bounds) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->arrange(self, node, core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "arrange");
    }

    void paint(HaylenInstance node, PainterClient painter, math::Rect2D bounds) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->paint(self, node, painter.getObject(), core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "paint");
    }

  private:
    const HaylenUiComponentKindTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
