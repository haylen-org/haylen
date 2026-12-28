// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `52d58c9ea448be930384bb760e7e88f28950fdde1c2f734d7153eb048d4c9a57`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.Layer`, which calls the table of its provider. A layer of a plugin in the layer stack of the UI, which draws above or below the GUIs of the app by its order and hears the input that the layers above it leave, such as the GUI of a tool that a plugin draws itself. The first layer that takes an event ends its way down, and a layer that takes a press keeps every later event of that pointer, key or action until it is released.
class LayerClient final {
  public:
    // What a pointer did.
    enum class PointerPhase : std::uint32_t {
        Down,
        Move,
        Up,
        Cancel,
        Wheel,
        Enter,
        Leave,
    };

    // The device of a pointer.
    enum class PointerDevice : std::uint32_t {
        Mouse,
        Touch,
        Pen,
    };

    // The bits of the modifier keys held with a key.
    enum class Modifier : std::uint32_t {
        Shift,
        Control,
        Alt,
        Super,
    };

    // The actions that move through the UI and use what has the focus.
    enum class NavigationAction : std::uint32_t {
        Accept,
        Cancel,
        Left,
        Right,
        Up,
        Down,
        Menu,
        Focus,
        PagePrevious,
        PageNext,
        First,
        Last,
    };

    // An event of a pointer over the UI.
    struct Pointer {
        static constexpr std::uint64_t kType = HAYLEN_UI_LAYER_POINTER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Layer.Pointer";

        LayerClient::PointerPhase phase{};
        std::uint64_t id{};
        LayerClient::PointerDevice device{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 scroll{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLayerPointer toC(const Pointer& value) noexcept {
            HaylenUiLayerPointer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.phase = static_cast<std::uint32_t>(value.phase);
            result.id = value.id;
            result.device = static_cast<std::uint32_t>(value.device);
            result.position = haylen::core::ContractValues::toC(value.position);
            result.scroll = haylen::core::ContractValues::toC(value.scroll);
            return result;
        }
        [[nodiscard]] static Pointer fromC(const HaylenUiLayerPointer& value) noexcept {
            Pointer result;
            result.phase = static_cast<LayerClient::PointerPhase>(value.phase);
            result.id = value.id;
            result.device = static_cast<LayerClient::PointerDevice>(value.device);
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.scroll = haylen::core::ContractValues::fromC(value.scroll);
            result.next = value.header.next;
            return result;
        }
    };

    // A key that went down, repeated or came up.
    struct Key {
        static constexpr std::uint64_t kType = HAYLEN_UI_LAYER_KEY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Layer.Key";

        std::string_view key{};
        bool down{};
        bool repeat{};
        std::uint32_t modifiers{};
        bool cancelled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLayerKey toC(const Key& value) noexcept {
            HaylenUiLayerKey result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.key = haylen::core::ContractValues::toC(value.key);
            result.down = value.down;
            result.repeat = value.repeat;
            result.modifiers = value.modifiers;
            result.cancelled = value.cancelled;
            return result;
        }
        [[nodiscard]] static Key fromC(const HaylenUiLayerKey& value) noexcept {
            Key result;
            result.key = haylen::core::ContractValues::fromC(value.key);
            result.down = value.down;
            result.repeat = value.repeat;
            result.modifiers = value.modifiers;
            result.cancelled = value.cancelled;
            result.next = value.header.next;
            return result;
        }
    };

    // An action of the navigation of the UI that a key, a gamepad or a remote pressed or released.
    struct Action {
        static constexpr std::uint64_t kType = HAYLEN_UI_LAYER_ACTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Layer.Action";

        LayerClient::NavigationAction action{};
        bool down{};
        bool cancelled{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiLayerAction toC(const Action& value) noexcept {
            HaylenUiLayerAction result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.action = static_cast<std::uint32_t>(value.action);
            result.down = value.down;
            result.cancelled = value.cancelled;
            return result;
        }
        [[nodiscard]] static Action fromC(const HaylenUiLayerAction& value) noexcept {
            Action result;
            result.action = static_cast<LayerClient::NavigationAction>(value.action);
            result.down = value.down;
            result.cancelled = value.cancelled;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Layer";

    LayerClient() = default;
    explicit LayerClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiLayerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->draw == nullptr) {
            return "the function \"draw\"";
        }
        return {};
    }

    [[nodiscard]] bool hitTest(haylen::math::Vec2 point) const noexcept {
        if (table->hitTest == nullptr) {
            return false;
        }
        return table->hitTest(self, haylen::core::ContractValues::toC(point));
    }

    [[nodiscard]] bool handlePointer(const LayerClient::Pointer& event) const {
        if (table->handlePointer == nullptr) {
            return false;
        }
        const HaylenUiLayerPointer eventValue = LayerClient::Pointer::toC(event);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handlePointer(self, &eventValue, &result, failure.getError());
        failure.check(code, kName, "handlePointer");
        return result;
    }

    [[nodiscard]] bool handleKey(const LayerClient::Key& event) const {
        if (table->handleKey == nullptr) {
            return false;
        }
        const HaylenUiLayerKey eventValue = LayerClient::Key::toC(event);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handleKey(self, &eventValue, &result, failure.getError());
        failure.check(code, kName, "handleKey");
        return result;
    }

    [[nodiscard]] bool handleAction(const LayerClient::Action& event) const {
        if (table->handleAction == nullptr) {
            return false;
        }
        const HaylenUiLayerAction eventValue = LayerClient::Action::toC(event);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->handleAction(self, &eventValue, &result, failure.getError());
        failure.check(code, kName, "handleAction");
        return result;
    }

    void draw(PainterClient painter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->draw(self, painter.getObject(), failure.getError());
        failure.check(code, kName, "draw");
    }

    [[nodiscard]] bool isAnimating() const noexcept {
        if (table->isAnimating == nullptr) {
            return false;
        }
        return table->isAnimating(self);
    }

  private:
    const HaylenUiLayerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::LayerClient::PointerPhase> : EnumTable<haylen::ui::LayerClient::PointerPhase> {
    static constexpr std::array<Entry, 7> kNames{{{"down", Value::Down}, {"move", Value::Move}, {"up", Value::Up}, {"cancel", Value::Cancel}, {"wheel", Value::Wheel}, {"enter", Value::Enter}, {"leave", Value::Leave}}};
};

template <> struct EnumNames<haylen::ui::LayerClient::PointerDevice> : EnumTable<haylen::ui::LayerClient::PointerDevice> {
    static constexpr std::array<Entry, 3> kNames{{{"mouse", Value::Mouse}, {"touch", Value::Touch}, {"pen", Value::Pen}}};
};

template <> struct EnumNames<haylen::ui::LayerClient::Modifier> : EnumTable<haylen::ui::LayerClient::Modifier> {
    static constexpr std::array<Entry, 4> kNames{{{"shift", Value::Shift}, {"control", Value::Control}, {"alt", Value::Alt}, {"super", Value::Super}}};
};

template <> struct EnumNames<haylen::ui::LayerClient::NavigationAction> : EnumTable<haylen::ui::LayerClient::NavigationAction> {
    static constexpr std::array<Entry, 12> kNames{{{"accept", Value::Accept}, {"cancel", Value::Cancel}, {"left", Value::Left}, {"right", Value::Right}, {"up", Value::Up}, {"down", Value::Down}, {"menu", Value::Menu}, {"focus", Value::Focus}, {"pagePrevious", Value::PagePrevious}, {"pageNext", Value::PageNext}, {"first", Value::First}, {"last", Value::Last}}};
};

} // namespace haylen::core
