#pragma once

#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/NodeEvent.hpp"

namespace haylen::test {

// A copy of an event that a node reported, which a test keeps after the frame that delivered it: the id of the node, the name that Lua hears it by, and its registered fields as JSON with the `part` and the `cell` of an event that came from a collection cell, as the table that Lua receives holds them.
struct RecordedEvent {
    std::string id;
    std::string name;
    core::Json value = core::Json::object();

    [[nodiscard]] static RecordedEvent record(const ui::NodeEvent& event);

  private:
    // The JSON of a field of the kinds that events of nodes carry, or null for another kind.
    [[nodiscard]] static core::Json toJson(const core::Variant& value);
};

} // namespace haylen::test
