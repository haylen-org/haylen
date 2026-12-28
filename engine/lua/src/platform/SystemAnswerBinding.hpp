#pragma once

#include <lua.hpp>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>

#include "haylen/platform/SystemAnswer.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::lua {
class Promise;
}

namespace haylen::lua::platform {

// Settles the promises of the calls that a platform may gate, such as the clipboard of `haylen.system` and the fullscreen of `haylen.window`, with a `SystemAnswer`, on the frame thread. A refusal rejects with the sentence in `message`, the code `denied` or `unsupported`, and the requirements that the project lacks in `data.missing`, and the app asked, so a rejection that nothing awaits never stops it.
class SystemAnswerBinding final {
  public:
    using Answer = std::function<void(haylen::platform::SystemAnswer)>;

    // Makes a call that answers later and pushes the promise that its answer settles on the frame thread, tied to the `owner` and the `cancel` of the options at index. The system keeps a request that the owner or the cancellation gives up later. A provider that refuses to take the request settles the promise too, so a script hears every refusal in one way.
    static int ask(lua_State* L, int options, std::string_view function, const std::function<void(Answer answer)>& call);

    // Resolves with the value on `granted`, or with nothing without one, and rejects anything else, which the engine logs once per sentence, so a call whose promise nothing awaits, such as a copy to the clipboard that a browser refused, still tells the developer why.
    static void settle(haylen::core::Engine& engine, const lua::Promise& promise, const haylen::platform::SystemAnswer& answer, std::optional<std::string> value = std::nullopt);

  private:
    static void reject(haylen::core::Engine& engine, const lua::Promise& promise, const haylen::platform::SystemAnswer& answer);

    // The sentences of the refused calls the engine logged, once each.
    static std::unordered_set<std::string> loggedRefusals;
};

} // namespace haylen::lua::platform
