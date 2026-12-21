#pragma once

namespace haylen::platform {

// Follows one report of the system, such as the battery, the theme or the languages, and reports it through `haylen.platform.SystemState`. Each platform has one observer for each report it gives, named after the public type of the report, which the plugin of its runtime keeps for the process. The plugin asks it to observe in the launch phase `haylen.launch.platform`, once the platform can tell its state, and to stop when the process ends, so it holds what it hears the system through in its own members and passes itself to the callbacks of the system.
class SystemObserver {
  public:
    SystemObserver() = default;
    SystemObserver(const SystemObserver&) = delete;
    SystemObserver& operator=(const SystemObserver&) = delete;
    virtual ~SystemObserver() = default;

    // Reports the state of the system now and starts to hear its changes.
    virtual void observe() = 0;

    // Stops hearing the changes, after which the system calls nothing of the observer.
    virtual void stop() = 0;
};

} // namespace haylen::platform
