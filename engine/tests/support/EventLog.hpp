#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::test {

// Records the events of the engine that scripts know by the given names into a list of lines, each the name of the event followed by the JSON of its registered fields when it has some, so a test compares the order and the values of what the engine published. It listens as long as it lives.
class EventLog final {
  public:
    EventLog(core::Engine& engine, std::vector<std::string>& lines, std::initializer_list<std::string_view> names);

    // Returns the registered fields of an event value as a JSON object, with enums by their names and objects left out.
    [[nodiscard]] static core::Json describe(const core::TypeDescriptor& type, const void* value);

  private:
    core::ConnectionScope connections;
};

} // namespace haylen::test
