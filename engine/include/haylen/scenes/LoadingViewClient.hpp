// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `5e88b63c3b78cf19433ea63b3778f46d889af04f943bca7316ec3f97e91dc77a`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenScenes.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::scenes {

// The client of the interface `haylen.scenes.LoadingView`, which calls the table of its provider. A view that its maker built whole, which shows while the next scene of a change loads, such as a view of a plugin or of scripts. It runs on real time, so it animates while the game is paused, and draws over the covered screen or over the scenes that still show.
class LoadingViewClient final {
  public:
    // How far the load of the next scene is.
    struct Progress {
        static constexpr std::uint64_t kType = HAYLEN_SCENES_LOADING_VIEW_PROGRESS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.scenes.LoadingView.Progress";

        float value{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenScenesLoadingViewProgress toC(const Progress& value) noexcept {
            HaylenScenesLoadingViewProgress result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.value = value.value;
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Progress fromC(const HaylenScenesLoadingViewProgress& value) noexcept {
            Progress result;
            result.value = value.value;
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.scenes.LoadingView";

    LoadingViewClient() = default;
    explicit LoadingViewClient(HaylenObject object) noexcept : table(static_cast<const HaylenScenesLoadingViewTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void enter() const {
        if (table->enter == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->enter(self, failure.getError());
        failure.check(code, kName, "enter");
    }

    void exit() const {
        if (table->exit == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->exit(self, failure.getError());
        failure.check(code, kName, "exit");
    }

    void update(float delta, const LoadingViewClient::Progress& progress) const {
        if (table->update == nullptr) {
            return;
        }
        const HaylenScenesLoadingViewProgress progressValue = LoadingViewClient::Progress::toC(progress);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, delta, &progressValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void render(const LoadingViewClient::Progress& progress) const {
        const HaylenScenesLoadingViewProgress progressValue = LoadingViewClient::Progress::toC(progress);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, &progressValue, failure.getError());
        failure.check(code, kName, "render");
    }

    void ui(const LoadingViewClient::Progress& progress) const {
        if (table->ui == nullptr) {
            return;
        }
        const HaylenScenesLoadingViewProgress progressValue = LoadingViewClient::Progress::toC(progress);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->ui(self, &progressValue, failure.getError());
        failure.check(code, kName, "ui");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenScenesLoadingViewTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::scenes
