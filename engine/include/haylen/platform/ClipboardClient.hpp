// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `94b1c7ec70203bca4057f5d68371f7d163cf88558783b073dbe7c491b4360f54`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/Answer.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Clipboard`, which calls the table of its provider. The clipboard of the system, which the app writes text to and reads text from. The runtime of a platform provides it where the platform has a clipboard that apps reach.
class ClipboardClient final {
  public:
    // What a read of the clipboard found.
    struct Contents {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_CLIPBOARD_CONTENTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Clipboard.Contents";

        Answer answer{};
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformClipboardContents toC(const Contents& value) noexcept {
            HaylenPlatformClipboardContents result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.answer = Answer::toC(value.answer);
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Contents fromC(const HaylenPlatformClipboardContents& value) noexcept {
            Contents result;
            result.answer = Answer::fromC(value.answer);
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Clipboard";
    static constexpr std::string_view kAbsent = "This platform has no clipboard that apps reach, so the app can neither copy nor paste, and its clipboard reads as empty.";

    ClipboardClient() = default;
    explicit ClipboardClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformClipboardTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setText(std::string_view text, HaylenCallback answer) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->setText(self, haylen::core::ContractValues::toC(text), answer, failure.getError());
        failure.check(code, kName, "setText");
    }

    [[nodiscard]] std::string_view getText() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getText(self));
    }

    void readText(HaylenCallback contents) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(contents);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->readText(self, contents, failure.getError());
        failure.check(code, kName, "readText");
    }

  private:
    const HaylenPlatformClipboardTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
