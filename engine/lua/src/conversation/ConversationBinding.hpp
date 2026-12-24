#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/conversation/Conversation.hpp"
#include "haylen/conversation/ConversationState.hpp"
#include "haylen/conversation/Extensions.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::conversation::Conversation> {
    static constexpr const char* kName = "haylen.Conversation";
    using Storage = std::shared_ptr<haylen::conversation::Conversation>;
};

template <> struct Type<haylen::conversation::ConversationState> {
    static constexpr const char* kName = "haylen.ConversationState";
    using Storage = std::shared_ptr<haylen::conversation::ConversationState>;
};

} // namespace haylen::lua

namespace haylen::lua::conversation {

// Installs `haylen.conversation` with the `Conversation` and `ConversationState` classes. Lines and choices resolve their text through the localization catalog, with the variables as the arguments of the text, and keep the key they came from.
class ConversationBinding final {
  public:
    // What `conversation:on` listens to.
    enum class Event : std::uint8_t {
        Command,
    };

    static void install(lua_State* L);
    static void pushConversation(lua_State* L, std::shared_ptr<haylen::conversation::Conversation> conversation);

  private:
    static constexpr std::array<std::string_view, 2> kStartFields{"variables", "seed"};
    static constexpr std::array<std::string_view, 1> kExtensionOptions{"owner"};

    [[nodiscard]] static const haylen::conversation::Extensions& getExtensions(lua_State* L);
    [[nodiscard]] static lua::Reference makeAdapter(lua_State* L, int function, const char* method, int (*adapter)(lua_State*));

    static void pushState(lua_State* L, std::shared_ptr<haylen::conversation::ConversationState> state);
    static void pushText(lua_State* L, const std::string& key, const haylen::core::Variant& arguments);
    static void deliver(haylen::conversation::ConversationState& state);

    static int open(lua_State* L);
    static int create(lua_State* L);
    static int addFunction(lua_State* L);
    static int addStepType(lua_State* L);
    static int callFunction(lua_State* L);
    static int runStep(lua_State* L);
    static int start(lua_State* L);
    static int restore(lua_State* L);
    static int texts(lua_State* L);
    static int nodes(lua_State* L);
    static int line(lua_State* L);
    static int choices(lua_State* L);
    static int finished(lua_State* L);
    static int variables(lua_State* L);
    static int node(lua_State* L);
    static int advance(lua_State* L);
    static int choose(lua_State* L);
    static int refreshChoices(lua_State* L);
    static int setVariable(lua_State* L);
    static int visits(lua_State* L);
    static int save(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::conversation

namespace haylen::core {

template <> struct EnumNames<haylen::lua::conversation::ConversationBinding::Event> : EnumTable<haylen::lua::conversation::ConversationBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"command", Value::Command}}};
};

} // namespace haylen::core
