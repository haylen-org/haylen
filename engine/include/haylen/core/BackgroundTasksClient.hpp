// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `c7dc32d1558a854773bf1a4d8cdd1d52a5dfffaba850cd81ef2cadd36e6d9f46`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/BackgroundTaskClient.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::core {

// The client of the service `haylen.core.BackgroundTasks`, which calls the table of its provider. The tasks that the system runs the app for in the background, such as a refresh that `BGTaskScheduler` of Apple platforms or WorkManager of Android scheduled. The plugin that scheduled a task adds it once the system wakes the app for it. Each task holds the engine for the reason `backgroundTask` until it ends, so an engine starts without a window for it when none runs and runs `source/background.lua` where the app has it, and the app hears `backgroundTaskStarted` and `backgroundTaskEnded`. A task ends when the app finishes it, when its seconds pass, which ends it as a failure before the system stops the app, when its plugin removes it because the system took its time back, or when its owner ends.
class BackgroundTasksClient final {
  public:
    // What a background task is.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_CORE_BACKGROUND_TASKS_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.BackgroundTasks.Description";

        std::string_view name{};
        float seconds{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreBackgroundTasksDescription toC(const Description& value) noexcept {
            HaylenCoreBackgroundTasksDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = core::ContractValues::toC(value.name);
            result.seconds = value.seconds;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenCoreBackgroundTasksDescription& value) noexcept {
            Description result;
            result.name = core::ContractValues::fromC(value.name);
            result.seconds = value.seconds;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.BackgroundTasks";

    BackgroundTasksClient() = default;
    explicit BackgroundTasksClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreBackgroundTasksTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(BackgroundTaskClient task, const BackgroundTasksClient::Description& description, HaylenOwner owner) const {
        const HaylenCoreBackgroundTasksDescription descriptionValue = BackgroundTasksClient::Description::toC(description);
        HaylenHandle result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, task.getObject(), &descriptionValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle task) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, task, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenCoreBackgroundTasksTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
