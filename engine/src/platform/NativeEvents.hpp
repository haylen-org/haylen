#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::platform {

// The native listeners of the events of the engine, which the native parts of plugins add through the contexts of their platform or through `haylen.platform.NativeReplies` from any thread, so every engine of the process hands the events of their names to the platform. The native replies of the process keep the one instance.
class NativeEvents final {
  public:
    // Adds a listener of the event that scripts hear by the name and returns its id. Throws `std::invalid_argument` for an empty name.
    [[nodiscard]] std::uint64_t add(std::string_view event);

    // Throws `std::invalid_argument` for a listener that is not there.
    void remove(std::uint64_t listener);

    // The names that any listener hears, each once.
    [[nodiscard]] std::vector<std::string> getNames() const;

    // Calls `changed` from the thread of each later change of the names, until `detach`, which waits for a call in flight, so the engine that runs follows the listeners.
    void attach(std::function<void()> changed);
    void detach() noexcept;

  private:
    mutable std::mutex mutex;
    std::map<std::uint64_t, std::string> listeners;
    std::map<std::string, std::size_t, std::less<>> counts;
    std::uint64_t nextListener = 1;
    std::function<void()> onChange;
};

} // namespace haylen::platform
