// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `9a59b241e4171b57b4adf7a13d44995614cf97b2553c3e240e0c80ffef62bd26`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/EffectParametersClient.hpp"

namespace haylen::text {

// The client of the interface `haylen.text.Effect`, which calls the table of its provider. An animation that rich text runs over the glyphs inside its tag, such as `[wave]`, which `Effects` holds.
class EffectClient final {
  public:
    // One glyph of the tag, whose `offset`, `color` and `visible` the effect changes in place, while the engine reads nothing back from the other fields.
    struct Glyph {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_EFFECT_GLYPH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.Effect.Glyph";

        std::uint32_t index{};
        std::uint32_t character{};
        char32_t codePoint{};
        haylen::math::Vec2 position{};
        haylen::math::Vec2 offset{};
        haylen::math::Color color{0.0F, 0.0F, 0.0F, 0.0F};
        bool visible{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextEffectGlyph toC(const Glyph& value) noexcept {
            HaylenTextEffectGlyph result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.index = value.index;
            result.character = value.character;
            result.codePoint = value.codePoint;
            result.position = haylen::core::ContractValues::toC(value.position);
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.color = haylen::core::ContractValues::toC(value.color);
            result.visible = value.visible;
            return result;
        }
        [[nodiscard]] static Glyph fromC(const HaylenTextEffectGlyph& value) noexcept {
            Glyph result;
            result.index = value.index;
            result.character = value.character;
            result.codePoint = value.codePoint;
            result.position = haylen::core::ContractValues::fromC(value.position);
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.color = haylen::core::ContractValues::fromC(value.color);
            result.visible = value.visible;
            result.next = value.header.next;
            return result;
        }
    };

    // The glyphs of one tag in one frame.
    struct Run {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_EFFECT_RUN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.Effect.Run";

        double time{};
        std::span<HaylenTextEffectGlyph> glyphs{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextEffectRun toC(const Run& value) noexcept {
            HaylenTextEffectRun result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.time = value.time;
            result.glyphs = value.glyphs.data();
            result.glyphsCount = value.glyphs.size();
            return result;
        }
        [[nodiscard]] static Run fromC(const HaylenTextEffectRun& value) noexcept {
            Run result;
            result.time = value.time;
            result.glyphs = value.glyphsCount == 0 ? std::span<HaylenTextEffectGlyph>() : std::span<HaylenTextEffectGlyph>(value.glyphs, value.glyphsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.Effect";

    EffectClient() = default;
    explicit EffectClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextEffectTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->apply == nullptr) {
            return "the function \"apply\"";
        }
        return {};
    }

    void apply(const EffectClient::Run& run, EffectParametersClient parameters) const {
        const HaylenTextEffectRun runValue = EffectClient::Run::toC(run);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, &runValue, parameters.getObject(), failure.getError());
        failure.check(code, kName, "apply");
    }

  private:
    const HaylenTextEffectTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
