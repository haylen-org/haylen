#pragma once

#include <string>

#include "haylen/core/Json.hpp"

namespace haylen::test {

// Plays a behavior graph from its JSON to its end, for the tests of hostile graphs and for the fuzzer. The graphs of `engine/tests/data/behaviors`, whose nodes together run every operation of the engine, start both.
class BehaviorGraphRun final {
  public:
    // Reads, compiles and plays a graph on a model with four nodes and two animations: every event of the app, a press and a pointer on its nodes and two seconds of updates. Returns the sentence that says why the graph does not run or why it stopped, or an empty text.
    [[nodiscard]] static std::string play(const core::Json& graph);
};

} // namespace haylen::test
