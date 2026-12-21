#pragma once

#include <string_view>

#include "runtime/web/SystemObserver.hpp"

namespace haylen::platform::web {

// Follows the languages of the browser. The engine reads them as it starts to observe them, from the page or, in the Worker mode, from the state that the page handed the worker, so the first app never starts in a language that the page then changes, and the page reports every later change.
class Languages final : public SystemObserver {
  public:
    Languages();

    void observe() override;

    // The page reports the languages as a JSON list of language tags, and a list that the engine cannot read fails the call with a sentence that says why.
    static void report(std::string_view json);
};

} // namespace haylen::platform::web
