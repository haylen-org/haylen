#include "core/kernel/BackgroundTasksService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// The task tells the system how the app finished it through the object of its plugin, whose failure reaches the code that finished it.
HaylenHandle BackgroundTasksService::add(BackgroundTaskClient task, const BackgroundTasksClient::Description& description, HaylenOwner owner) {
    if (!task.isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The service \"{}\" starts no task without the object that implements it.", BackgroundTasksClient::kName));
    }

    if (owner == 0) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("The background task \"{}\" needs an owner, whose end ends the task. Make one with \"Lifetimes.create\".", description.name));
    }

    BackgroundTasks::Task started{.name = std::string(description.name), .seconds = description.seconds, .finish = [task](bool succeeded) { task.finish(succeeded); }};
    try {
        return tasks.start(std::move(started), lifetimes.toLifetime(owner));
    } catch (const std::invalid_argument& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void BackgroundTasksService::remove(HaylenHandle task) {
    if (!tasks.expire(task)) {
        throw ContractError(HAYLEN_RESULT_STALE, "The background task ended already, so the system took back no time of it.");
    }
}

} // namespace haylen::core
