// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `045364c7d588955ce6efa57957d7db707e42e7ad41d394c1e6e32df932b8533f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::content {

// The client of the interface `haylen.content.UpdateScreen`, which calls the table of its provider. A screen that a plugin implements, which shows the content that the start of the app waits for, such as a screen in the art of the app with a game to play while it downloads.
class UpdateScreenClient final {
  public:
    // Where the content that the start waits for stands.
    struct Progress {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_UPDATE_SCREEN_PROGRESS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.UpdateScreen.Progress";

        std::uint64_t receivedBytes{};
        std::uint64_t totalBytes{};
        bool failed{};
        bool canQuit{};
        std::string_view status{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentUpdateScreenProgress toC(const Progress& value) noexcept {
            HaylenContentUpdateScreenProgress result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.receivedBytes = value.receivedBytes;
            result.totalBytes = value.totalBytes;
            result.failed = value.failed;
            result.canQuit = value.canQuit;
            result.status = haylen::core::ContractValues::toC(value.status);
            return result;
        }
        [[nodiscard]] static Progress fromC(const HaylenContentUpdateScreenProgress& value) noexcept {
            Progress result;
            result.receivedBytes = value.receivedBytes;
            result.totalBytes = value.totalBytes;
            result.failed = value.failed;
            result.canQuit = value.canQuit;
            result.status = haylen::core::ContractValues::fromC(value.status);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.content.UpdateScreen";

    UpdateScreenClient() = default;
    explicit UpdateScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentUpdateScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->show == nullptr) {
            return "the function \"show\"";
        }
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        if (table->hide == nullptr) {
            return "the function \"hide\"";
        }
        return {};
    }

    void show() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, failure.getError());
        failure.check(code, kName, "show");
    }

    void update(const UpdateScreenClient::Progress& progress) const {
        if (table->update == nullptr) {
            return;
        }
        const HaylenContentUpdateScreenProgress progressValue = UpdateScreenClient::Progress::toC(progress);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &progressValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void render() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, failure.getError());
        failure.check(code, kName, "render");
    }

    void hide() const noexcept {
        table->hide(self);
    }

  private:
    const HaylenContentUpdateScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content
