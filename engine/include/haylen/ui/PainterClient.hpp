// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `d6f31e86a756784c198232c381208de310ea62b56cdc80e6f314531715518e07`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

// The client of the interface `haylen.ui.Painter`, which calls the table of its provider. What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it.
class PainterClient final {
  public:
    // A font of the theme by what it writes.
    enum class FontRole : std::uint32_t {
        Body,
        Caption,
        Button,
        Heading,
        Title,
        Monospace,
    };

    // Where the lines of a paragraph lie in the width of their bounds.
    enum class TextAlignment : std::uint32_t {
        Start,
        Center,
        End,
    };

    // A font of the theme as the node around it resolves it.
    struct Font {
        static constexpr std::uint64_t kType = HAYLEN_UI_PAINTER_FONT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Painter.Font";

        std::string_view family{};
        float size{};
        bool bold{};
        bool italic{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiPainterFont toC(const Font& value) noexcept {
            HaylenUiPainterFont result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.family = haylen::core::ContractValues::toC(value.family);
            result.size = value.size;
            result.bold = value.bold;
            result.italic = value.italic;
            return result;
        }
        [[nodiscard]] static Font fromC(const HaylenUiPainterFont& value) noexcept {
            Font result;
            result.family = haylen::core::ContractValues::fromC(value.family);
            result.size = value.size;
            result.bold = value.bold;
            result.italic = value.italic;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Painter";

    PainterClient() = default;
    explicit PainterClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiPainterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->fillRect == nullptr) {
            return "the function \"fillRect\"";
        }
        if (table->strokeRect == nullptr) {
            return "the function \"strokeRect\"";
        }
        if (table->fillCircle == nullptr) {
            return "the function \"fillCircle\"";
        }
        if (table->drawLine == nullptr) {
            return "the function \"drawLine\"";
        }
        if (table->drawText == nullptr) {
            return "the function \"drawText\"";
        }
        if (table->drawImage == nullptr) {
            return "the function \"drawImage\"";
        }
        if (table->pushClip == nullptr) {
            return "the function \"pushClip\"";
        }
        if (table->popClip == nullptr) {
            return "the function \"popClip\"";
        }
        if (table->drawBox == nullptr) {
            return "the function \"drawBox\"";
        }
        if (table->getTextColor == nullptr) {
            return "the function \"getTextColor\"";
        }
        if (table->getStyleColor == nullptr) {
            return "the function \"getStyleColor\"";
        }
        if (table->getStyleNumber == nullptr) {
            return "the function \"getStyleNumber\"";
        }
        return {};
    }

    void fillRect(haylen::math::Rect2D bounds, float radius, haylen::math::Color color) const noexcept {
        table->fillRect(self, haylen::core::ContractValues::toC(bounds), radius, haylen::core::ContractValues::toC(color));
    }

    void strokeRect(haylen::math::Rect2D bounds, float radius, float width, haylen::math::Color color) const noexcept {
        table->strokeRect(self, haylen::core::ContractValues::toC(bounds), radius, width, haylen::core::ContractValues::toC(color));
    }

    void fillCircle(haylen::math::Vec2 center, float radius, haylen::math::Color color) const noexcept {
        table->fillCircle(self, haylen::core::ContractValues::toC(center), radius, haylen::core::ContractValues::toC(color));
    }

    void drawLine(haylen::math::Vec2 from, haylen::math::Vec2 to, float width, haylen::math::Color color) const noexcept {
        table->drawLine(self, haylen::core::ContractValues::toC(from), haylen::core::ContractValues::toC(to), width, haylen::core::ContractValues::toC(color));
    }

    void drawText(haylen::math::Rect2D bounds, std::string_view text, haylen::math::Color color) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawText(self, haylen::core::ContractValues::toC(bounds), haylen::core::ContractValues::toC(text), haylen::core::ContractValues::toC(color), failure.getError());
        failure.check(code, kName, "drawText");
    }

    void drawImage(std::string_view path, haylen::math::Rect2D bounds, haylen::math::Color tint) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawImage(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(bounds), haylen::core::ContractValues::toC(tint), failure.getError());
        failure.check(code, kName, "drawImage");
    }

    void pushClip(haylen::math::Rect2D bounds, float radius) const noexcept {
        table->pushClip(self, haylen::core::ContractValues::toC(bounds), radius);
    }

    void popClip() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->popClip(self, failure.getError());
        failure.check(code, kName, "popClip");
    }

    void drawBox(std::string_view part, haylen::math::Rect2D bounds) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawBox(self, haylen::core::ContractValues::toC(part), haylen::core::ContractValues::toC(bounds), failure.getError());
        failure.check(code, kName, "drawBox");
    }

    [[nodiscard]] haylen::math::Color getTextColor(std::string_view part) const {
        HaylenColor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTextColor(self, haylen::core::ContractValues::toC(part), &result, failure.getError());
        failure.check(code, kName, "getTextColor");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] haylen::math::Color getStyleColor(std::string_view part, std::string_view property) const {
        HaylenColor result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getStyleColor(self, haylen::core::ContractValues::toC(part), haylen::core::ContractValues::toC(property), &result, failure.getError());
        failure.check(code, kName, "getStyleColor");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] float getStyleNumber(std::string_view part, std::string_view property) const {
        float result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getStyleNumber(self, haylen::core::ContractValues::toC(part), haylen::core::ContractValues::toC(property), &result, failure.getError());
        failure.check(code, kName, "getStyleNumber");
        return result;
    }

    void drawParagraph(haylen::math::Rect2D bounds, std::string_view text, PainterClient::FontRole font, haylen::math::Color color, PainterClient::TextAlignment align) const {
        if (table->drawParagraph == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The painter draws text only as one line in the body font.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawParagraph(self, haylen::core::ContractValues::toC(bounds), haylen::core::ContractValues::toC(text), static_cast<std::uint32_t>(font), haylen::core::ContractValues::toC(color), static_cast<std::uint32_t>(align), failure.getError());
        failure.check(code, kName, "drawParagraph");
    }

    [[nodiscard]] PainterClient::Font getFont(PainterClient::FontRole font) const {
        if (table->getFont == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The painter tells no font of the theme.");
        }
        HaylenUiPainterFont result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFont(self, static_cast<std::uint32_t>(font), &result, failure.getError());
        failure.check(code, kName, "getFont");
        return PainterClient::Font::fromC(result);
    }

    void drawList(HaylenHandle list, haylen::math::Vec2 origin) const {
        if (table->drawList == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The painter draws no draw list.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->drawList(self, list, haylen::core::ContractValues::toC(origin), failure.getError());
        failure.check(code, kName, "drawList");
    }

  private:
    const HaylenUiPainterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::PainterClient::FontRole> : EnumTable<haylen::ui::PainterClient::FontRole> {
    static constexpr std::array<Entry, 6> kNames{{{"body", Value::Body}, {"caption", Value::Caption}, {"button", Value::Button}, {"heading", Value::Heading}, {"title", Value::Title}, {"monospace", Value::Monospace}}};
};

template <> struct EnumNames<haylen::ui::PainterClient::TextAlignment> : EnumTable<haylen::ui::PainterClient::TextAlignment> {
    static constexpr std::array<Entry, 3> kNames{{{"start", Value::Start}, {"center", Value::Center}, {"end", Value::End}}};
};

} // namespace haylen::core
