#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/text/Buffer.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::Buffer> {
    static constexpr const char* kName = "haylen.TextBuffer";
    using Storage = std::shared_ptr<haylen::text::Buffer>;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Installs the `TextBuffer` class of `haylen.text`: a document with its selection and its undo history, which every edit goes through, and the `change` event that tells what each edit changed.
class BufferBinding final {
  public:
    // What `buffer:on` listens to.
    enum class Event : std::uint8_t {
        Change,
    };

    static void install(lua_State* L);

    // Reads the list of `{from, to, text}` changes on top of the stack, made for a text of the length, as the event of a change holds them.
    [[nodiscard]] static haylen::text::ChangeSet readChanges(lua_State* L, std::size_t length);

    // Makes a buffer with `newBuffer(text, options)`, where `options` takes the `pause` that joins typing into one undo step and the `limit` of undo steps.
    static int newBuffer(lua_State* L);

  private:
    // Marks the Lua thread that edits the buffer, so the listeners of its changes run on it, and restores the thread before it when the edit ends.
    class EditingScope final {
      public:
        explicit EditingScope(lua_State* L) noexcept;
        ~EditingScope();

        EditingScope(const EditingScope&) = delete;
        EditingScope& operator=(const EditingScope&) = delete;

      private:
        lua_State* previous;
    };

    static constexpr std::array<std::string_view, 3> kBufferFields{"pause", "limit", "memory"};
    static constexpr std::array<std::string_view, 4> kTransactionFields{"changes", "selection", "kind", "time"};
    static constexpr std::array<std::string_view, 3> kChangeFields{"from", "to", "text"};
    static constexpr std::array<std::string_view, 2> kReplaceFields{"kind", "time"};

    inline static lua_State* editing = nullptr;

    static int document(lua_State* L);
    static int text(lua_State* L);
    static int size(lua_State* L);
    static int lineCount(lua_State* L);
    static int getSelection(lua_State* L);
    static int setSelection(lua_State* L);
    static int canUndo(lua_State* L);
    static int canRedo(lua_State* L);
    static int saved(lua_State* L);
    static int revision(lua_State* L);
    static int hasRevision(lua_State* L);
    static int noteMemory(lua_State* L);
    static int apply(lua_State* L);
    static int replace(lua_State* L);
    static int undo(lua_State* L);
    static int redo(lua_State* L);
    static int reset(lua_State* L);
    static int markSaved(lua_State* L);
    static int beginGroup(lua_State* L);
    static int endGroup(lua_State* L);
    static int breakGroup(lua_State* L);
    static int beginComposition(lua_State* L);
    static int endComposition(lua_State* L);
    static int completeSelection(lua_State* L);
    static int on(lua_State* L);

    [[nodiscard]] static double now() noexcept;
    static void pushChanges(lua_State* L, const haylen::text::ChangeSet& changes);
    static void notify(const lua::Owners::Function& function, lua_State* main, const haylen::text::Buffer::Change& change);
};

} // namespace haylen::lua::text

namespace haylen::core {

template <> struct EnumNames<haylen::lua::text::BufferBinding::Event> : EnumTable<haylen::lua::text::BufferBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"change", Value::Change}}};
};

} // namespace haylen::core
