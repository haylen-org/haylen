#pragma once

#include "haylen/core/BackgroundTaskClient.hpp"
#include "haylen/core/BackgroundTasksClient.hpp"
#include "haylen/core/BackgroundTasksProvider.hpp"

namespace haylen::core {

class BackgroundTasks;
class LifetimesService;

// The provider of `haylen.core.BackgroundTasks`, which starts the background tasks of plugins in the kernel of the process and hands each one how the app finished it.
class BackgroundTasksService final : public BackgroundTasksProvider {
  public:
    BackgroundTasksService(BackgroundTasks& target, const LifetimesService& owners) noexcept : tasks(target), lifetimes(owners) {}

    [[nodiscard]] HaylenHandle add(BackgroundTaskClient task, const BackgroundTasksClient::Description& description, HaylenOwner owner) override;
    void remove(HaylenHandle task) override;

  private:
    BackgroundTasks& tasks;
    const LifetimesService& lifetimes;
};

} // namespace haylen::core
