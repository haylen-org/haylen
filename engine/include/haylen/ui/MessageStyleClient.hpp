// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `afe6de546d20c44ee488931f2171a265472c9f2985c1e4337d974ea382d9ace5`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.MessageStyle`, which calls the table of its provider. How the messages of a style behave, which `haylen.ui.MessageStyles` keeps by name, such as a bubble of a chat. The theme paints every style. The service reads the traits of the style once as it adds it, and a message keeps them from the moment it is shown.
class MessageStyleClient final {
  public:
    // Where the messages of the style stack when they name no position, the middle, the start or the end of the top or bottom edge of the safe area.
    enum class Position : std::uint32_t {
        Top,
        TopStart,
        TopEnd,
        Bottom,
        BottomStart,
        BottomEnd,
    };

    // The corners that round the messages of the style.
    enum class Corners : std::uint32_t {
        Pill,
        Control,
        Panel,
    };

    // How far a message of the style travels as it comes in.
    enum class Travel : std::uint32_t {
        Margin,
        Height,
    };

    // How the messages of the style behave.
    struct Traits {
        static constexpr std::uint64_t kType = HAYLEN_UI_MESSAGE_STYLE_TRAITS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.MessageStyle.Traits";

        MessageStyleClient::Position position{};
        float duration{};
        float actionDuration{};
        std::uint32_t limit{};
        bool replaces{};
        bool fill{};
        MessageStyleClient::Corners corners{};
        MessageStyleClient::Travel travel{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiMessageStyleTraits toC(const Traits& value) noexcept {
            HaylenUiMessageStyleTraits result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.position = static_cast<std::uint32_t>(value.position);
            result.duration = value.duration;
            result.actionDuration = value.actionDuration;
            result.limit = value.limit;
            result.replaces = value.replaces;
            result.fill = value.fill;
            result.corners = static_cast<std::uint32_t>(value.corners);
            result.travel = static_cast<std::uint32_t>(value.travel);
            return result;
        }
        [[nodiscard]] static Traits fromC(const HaylenUiMessageStyleTraits& value) noexcept {
            Traits result;
            result.position = static_cast<MessageStyleClient::Position>(value.position);
            result.duration = value.duration;
            result.actionDuration = value.actionDuration;
            result.limit = value.limit;
            result.replaces = value.replaces;
            result.fill = value.fill;
            result.corners = static_cast<MessageStyleClient::Corners>(value.corners);
            result.travel = static_cast<MessageStyleClient::Travel>(value.travel);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.MessageStyle";

    MessageStyleClient() = default;
    explicit MessageStyleClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiMessageStyleTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->describe == nullptr) {
            return "the function \"describe\"";
        }
        return {};
    }

    [[nodiscard]] MessageStyleClient::Traits describe() const {
        HaylenUiMessageStyleTraits result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, &result, failure.getError());
        failure.check(code, kName, "describe");
        return MessageStyleClient::Traits::fromC(result);
    }

  private:
    const HaylenUiMessageStyleTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::MessageStyleClient::Position> : EnumTable<haylen::ui::MessageStyleClient::Position> {
    static constexpr std::array<Entry, 6> kNames{{{"top", Value::Top}, {"topStart", Value::TopStart}, {"topEnd", Value::TopEnd}, {"bottom", Value::Bottom}, {"bottomStart", Value::BottomStart}, {"bottomEnd", Value::BottomEnd}}};
};

template <> struct EnumNames<haylen::ui::MessageStyleClient::Corners> : EnumTable<haylen::ui::MessageStyleClient::Corners> {
    static constexpr std::array<Entry, 3> kNames{{{"pill", Value::Pill}, {"control", Value::Control}, {"panel", Value::Panel}}};
};

template <> struct EnumNames<haylen::ui::MessageStyleClient::Travel> : EnumTable<haylen::ui::MessageStyleClient::Travel> {
    static constexpr std::array<Entry, 2> kNames{{{"margin", Value::Margin}, {"height", Value::Height}}};
};

} // namespace haylen::core
