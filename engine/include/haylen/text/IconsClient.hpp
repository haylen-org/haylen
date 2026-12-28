// The command "haylen engine contract" generates this file from `engine/contract/text.json`, and the digest of the rest of the file is `ef40c0c37a722595b903da6c957ca0b4f56c346e41cc22efb37f6b0dd08366b1`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenText.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// The client of the service `haylen.text.Icons`, which calls the table of its provider. The icons that `[icon=name]` shows inside a rich text, such as the buttons of a gamepad.
class IconsClient final {
  public:
    // The picture of an icon.
    struct Icon {
        static constexpr std::uint64_t kType = HAYLEN_TEXT_ICONS_ICON_TYPE;
        static constexpr std::string_view kTypeName = "haylen.text.Icons.Icon";

        std::string_view path{};
        haylen::math::Rect2D source{};
        haylen::math::Vec2 size{};
        HaylenHandle texture{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenTextIconsIcon toC(const Icon& value) noexcept {
            HaylenTextIconsIcon result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            result.source = haylen::core::ContractValues::toC(value.source);
            result.size = haylen::core::ContractValues::toC(value.size);
            result.texture = value.texture;
            return result;
        }
        [[nodiscard]] static Icon fromC(const HaylenTextIconsIcon& value) noexcept {
            Icon result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.source = haylen::core::ContractValues::fromC(value.source);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.texture = value.texture;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.text.Icons";

    IconsClient() = default;
    explicit IconsClient(HaylenObject object) noexcept : table(static_cast<const HaylenTextIconsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, const IconsClient::Icon& icon, HaylenOwner owner) const {
        const HaylenTextIconsIcon iconValue = IconsClient::Icon::toC(icon);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), &iconValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle icon) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, icon, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenTextIconsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::text
