// The command "haylen engine contract" generates this file from `engine/contract/input.json`, and the digest of the rest of the file is `ec58fee9dfac5e9debce1e345841d17dae16121d9fe3f2e4f0cbbb952c290a76`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenInput.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/GamepadLabels.hpp"

namespace haylen::input {

// The client of the interface `haylen.input.GlyphSet`, which calls the table of its provider. A set of glyphs that a plugin implements, the pictures of the controls of the devices it knows, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of an app, which prompts show for the bindings of the actions.
class GlyphSetClient final {
  public:
    // The control whose glyph a prompt shows.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_INPUT_GLYPH_SET_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.input.GlyphSet.Request";

        std::string_view binding{};
        std::uint32_t gamepad{};
        haylen::platform::GamepadLabels labels{};
        std::string_view gamepadName{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenInputGlyphSetRequest toC(const Request& value) noexcept {
            HaylenInputGlyphSetRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.binding = haylen::core::ContractValues::toC(value.binding);
            result.gamepad = value.gamepad;
            result.labels = static_cast<std::uint32_t>(value.labels);
            result.gamepadName = haylen::core::ContractValues::toC(value.gamepadName);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenInputGlyphSetRequest& value) noexcept {
            Request result;
            result.binding = haylen::core::ContractValues::fromC(value.binding);
            result.gamepad = value.gamepad;
            result.labels = static_cast<haylen::platform::GamepadLabels>(value.labels);
            result.gamepadName = haylen::core::ContractValues::fromC(value.gamepadName);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.input.GlyphSet";

    GlyphSetClient() = default;
    explicit GlyphSetClient(HaylenObject object) noexcept : table(static_cast<const HaylenInputGlyphSetTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->find == nullptr) {
            return "the function \"find\"";
        }
        return {};
    }

    [[nodiscard]] std::string_view find(const GlyphSetClient::Request& request) const {
        const HaylenInputGlyphSetRequest requestValue = GlyphSetClient::Request::toC(request);
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->find(self, &requestValue, &result, failure.getError());
        failure.check(code, kName, "find");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenInputGlyphSetTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::input
