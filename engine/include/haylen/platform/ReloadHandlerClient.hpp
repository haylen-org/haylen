// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fcb3be48917e02f68d0c9bb04a0d29aa2eef228b7e338d2e97c82081af048322`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.ReloadHandler`, which calls the table of its provider. Decides how a changed file of a folder or an extension reloads in development, such as the sources of the runtime of another language, in the place of the rules of hot reload for those files.
class ReloadHandlerClient final {
  public:
    // What the reload of a file did.
    enum class Change : std::uint32_t {
        InPlace,
        NextLoad,
        Restart,
    };

    // What the reload of a file did and why.
    struct Result {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_RELOAD_HANDLER_RESULT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.ReloadHandler.Result";

        ReloadHandlerClient::Change change{};
        std::string_view reason{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformReloadHandlerResult toC(const Result& value) noexcept {
            HaylenPlatformReloadHandlerResult result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.change = static_cast<std::uint32_t>(value.change);
            result.reason = haylen::core::ContractValues::toC(value.reason);
            return result;
        }
        [[nodiscard]] static Result fromC(const HaylenPlatformReloadHandlerResult& value) noexcept {
            Result result;
            result.change = static_cast<ReloadHandlerClient::Change>(value.change);
            result.reason = haylen::core::ContractValues::fromC(value.reason);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.ReloadHandler";

    ReloadHandlerClient() = default;
    explicit ReloadHandlerClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformReloadHandlerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->reload == nullptr) {
            return "the function \"reload\"";
        }
        return {};
    }

    [[nodiscard]] ReloadHandlerClient::Result reload(std::string_view path) const {
        HaylenPlatformReloadHandlerResult result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reload(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "reload");
        return ReloadHandlerClient::Result::fromC(result);
    }

  private:
    const HaylenPlatformReloadHandlerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::ReloadHandlerClient::Change> : EnumTable<haylen::platform::ReloadHandlerClient::Change> {
    static constexpr std::array<Entry, 3> kNames{{{"inPlace", Value::InPlace}, {"nextLoad", Value::NextLoad}, {"restart", Value::Restart}}};
};

} // namespace haylen::core
