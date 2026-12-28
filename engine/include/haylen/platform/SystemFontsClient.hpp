// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `063ba2b74eab8849c9637a025a14c7bfbd6f1159fcb87391c96f08a34e3288ba`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.SystemFonts`, which calls the table of its provider. The fonts of the system, which draw the characters that no font of the app holds, as the platform hands them to apps.
class SystemFontsClient final {
  public:
    // A face of a font of the system.
    struct Face {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SYSTEM_FONTS_FACE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.SystemFonts.Face";

        std::string_view name{};
        std::string_view file{};
        std::uint32_t index{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemFontsFace toC(const Face& value) noexcept {
            HaylenPlatformSystemFontsFace result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.file = haylen::core::ContractValues::toC(value.file);
            result.index = value.index;
            return result;
        }
        [[nodiscard]] static Face fromC(const HaylenPlatformSystemFontsFace& value) noexcept {
            Face result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.file = haylen::core::ContractValues::fromC(value.file);
            result.index = value.index;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.SystemFonts";
    static constexpr std::string_view kAbsent = "This platform hands no font of the system to apps, so a character that no font of the app holds draws without a glyph.";

    SystemFontsClient() = default;
    explicit SystemFontsClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSystemFontsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SystemFontsClient::Face find(std::uint32_t codePoint) const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformSystemFontsFace result{};
        table->find(self, codePoint, &result);
        return SystemFontsClient::Face::fromC(result);
    }

    [[nodiscard]] std::span<const std::byte> read(const SystemFontsClient::Face& face) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformSystemFontsFace faceValue = SystemFontsClient::Face::toC(face);
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, &faceValue, &result, failure.getError());
        failure.check(code, kName, "read");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenPlatformSystemFontsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
