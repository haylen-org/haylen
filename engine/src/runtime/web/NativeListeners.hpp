#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace haylen::platform::web {

// The events of the engine that the web modules of plugins hear. The page keeps the listeners of every module and names each event here once while one of them hears it, so the process keeps the one native listener of each event that the page holds.
class NativeListeners final {
  public:
    void add(std::string_view event);
    void remove(std::string_view event);

  private:
    std::map<std::string, std::uint64_t, std::less<>> listeners;
};

} // namespace haylen::platform::web
