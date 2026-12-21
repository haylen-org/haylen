// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `1b9c80074e71bad5124ba01ed122a336854ab83ddb1317b3b3b9d9992e3b670d`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The client of the interface `haylen.content.KeyProvider`, which calls the table of its provider. Gives the content keys that decrypt a protected release by their IDs, such as the keys that the service of an online game gives once the player signed in. Every thread asks it, the engine wipes every key once it derived its subkeys, and no key ever reaches Lua. The engine lets the provider go once with `release`, and no call reaches it after that.
class KeyProviderClient final {
  public:
    // The ID of a content key that a listing writes.
    struct KeyId {
        std::span<const std::byte> id{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentKeyProviderKeyId toC(const KeyId& value) noexcept {
            HaylenContentKeyProviderKeyId result{};
            result.header.type = HAYLEN_CONTENT_KEY_PROVIDER_KEY_ID_TYPE;
            result.header.next = value.next;
            result.id = haylen::core::ContractValues::toC(value.id);
            return result;
        }
        [[nodiscard]] static KeyId fromC(const HaylenContentKeyProviderKeyId& value) noexcept {
            KeyId result;
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer to a request for a key.
    struct Answer {
        bool given{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentKeyProviderAnswer toC(const Answer& value) noexcept {
            HaylenContentKeyProviderAnswer result{};
            result.header.type = HAYLEN_CONTENT_KEY_PROVIDER_ANSWER_TYPE;
            result.header.next = value.next;
            result.given = value.given;
            return result;
        }
        [[nodiscard]] static Answer fromC(const HaylenContentKeyProviderAnswer& value) noexcept {
            Answer result;
            result.given = value.given;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.content.KeyProvider";

    KeyProviderClient() = default;
    explicit KeyProviderClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentKeyProviderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void getKeyIds(HaylenSink ids) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getKeyIds(self, ids, failure.getError());
        failure.check(code, kName, "getKeyIds");
    }

    [[nodiscard]] bool getKey(std::span<const std::byte> id, varn_dataview* target) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getKey(self, haylen::core::ContractValues::toC(id), target, &result, failure.getError());
        failure.check(code, kName, "getKey");
        return result;
    }

    void requestKey(std::span<const std::byte> id, HaylenCallback done) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestKey(self, haylen::core::ContractValues::toC(id), done, failure.getError());
        failure.check(code, kName, "requestKey");
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenContentKeyProviderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
