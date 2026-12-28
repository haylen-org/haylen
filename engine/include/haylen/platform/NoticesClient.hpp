// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `015cb0f990698193d9fa07a012932accbb698e4cd3fd5b9dc5045b52c1492436`.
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

namespace haylen::platform {

// The client of the service `haylen.platform.Notices`, which calls the table of its provider. The notices that the product of the app carries in its folder `licenses/`: the index `haylen-licenses.json`, which lists every license by the name of its software, its SPDX name and its file, and the texts that it lists.
class NoticesClient final {
  public:
    // What a read of a file of the notices found.
    struct Contents {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NOTICES_CONTENTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Notices.Contents";

        std::string_view text{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNoticesContents toC(const Contents& value) noexcept {
            HaylenPlatformNoticesContents result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Contents fromC(const HaylenPlatformNoticesContents& value) noexcept {
            Contents result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Notices";
    static constexpr std::string_view kAbsent = "This platform hands the app no file of its notices, so the app cannot read the licenses of what it ships.";

    NoticesClient() = default;
    explicit NoticesClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNoticesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void read(std::string_view file, HaylenCallback contents) const {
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
        const HaylenResult code = table->read(self, haylen::core::ContractValues::toC(file), contents, failure.getError());
        failure.check(code, kName, "read");
    }

  private:
    const HaylenPlatformNoticesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
