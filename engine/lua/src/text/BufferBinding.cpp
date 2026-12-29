#include "text/BufferBinding.hpp"

#include <lua.hpp>

#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "text/DocumentBinding.hpp"

namespace haylen::lua::text {

BufferBinding::EditingScope::EditingScope(lua_State* L) noexcept : previous(editing) {
    editing = L;
}

BufferBinding::EditingScope::~EditingScope() {
    editing = previous;
}

int BufferBinding::newBuffer(lua_State* L) {
    const std::string_view content = lua_isnoneornil(L, 1) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 1);
    haylen::text::History::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kBufferFields});
        fields.read("pause", options.pause);
        fields.read("limit", options.limit);
        fields.read("memory", options.memory);
    }

    lua::Userdata::emplace<haylen::text::Buffer>(L, std::make_shared<haylen::text::Buffer>(haylen::text::Document(content), options));
    return 1;
}

int BufferBinding::document(lua_State* L) {
    lua::Userdata::emplace<haylen::text::Document>(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getDocument());
    return 1;
}

int BufferBinding::text(lua_State* L) {
    const std::string content = lua::Userdata::check<haylen::text::Buffer>(L, 1).getDocument().getText();
    lua_pushlstring(L, content.data(), content.size());
    return 1;
}

int BufferBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getDocument().size());
    return 1;
}

int BufferBinding::lineCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getDocument().getLineCount());
    return 1;
}

int BufferBinding::getSelection(lua_State* L) {
    DocumentBinding::pushSelection(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getSelection());
    return 1;
}

int BufferBinding::setSelection(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).setSelection(DocumentBinding::readSelection(L, 3));
    return 0;
}

int BufferBinding::canUndo(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().canUndo());
    return 1;
}

int BufferBinding::canRedo(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().canRedo());
    return 1;
}

int BufferBinding::revision(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().getRevision());
    return 1;
}

int BufferBinding::hasRevision(lua_State* L) {
    const haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    const lua_Integer revision = luaL_checkinteger(L, 2);
    lua::Stack::push(L, revision >= 0 && buffer.getHistory().hasRevision(static_cast<std::uint64_t>(revision)));
    return 1;
}

int BufferBinding::noteMemory(lua_State* L) {
    const lua_Integer bytes = luaL_checkinteger(L, 2);
    if (bytes < 0) {
        throw std::runtime_error("The memory beside a step of undo is a count of bytes of zero or more.");
    }

    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().noteMemory(static_cast<std::size_t>(bytes));
    return 0;
}

int BufferBinding::saved(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().isSaved());
    return 1;
}

// Applies `{changes = {{from, to, text}, ...}, selection, kind, time}`, whose changes count offsets of the text before the edit, sorted and apart. Without a selection, the selection follows the changes, and without a time the edit takes the time of the clock.
int BufferBinding::apply(lua_State* L) {
    haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kTransactionFields});
    lua_getfield(L, 2, "changes");
    haylen::text::Transaction transaction{.changes = readChanges(L, buffer.getDocument().size()), .selectionBefore = buffer.getSelection(), .selectionAfter = {}};
    lua_pop(L, 1);

    lua_getfield(L, 2, "selection");
    transaction.selectionAfter = lua_isnil(L, -1) ? buffer.getSelection().map(transaction.changes) : DocumentBinding::readSelection(L, -1);
    lua_pop(L, 1);
    transaction.time = now();
    fields.read("kind", transaction.kind);
    fields.read("time", transaction.time);

    const EditingScope scope(L);
    buffer.apply(transaction);
    return 0;
}

int BufferBinding::replace(lua_State* L) {
    haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    const auto from = lua::Stack::read<std::size_t>(L, 2);
    const auto to = lua::Stack::read<std::size_t>(L, 3);
    const auto content = lua::Stack::read<std::string_view>(L, 4);
    haylen::text::Transaction::Kind kind = haylen::text::Transaction::Kind::Command;
    double time = now();
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kReplaceFields});
        fields.read("kind", kind);
        fields.read("time", time);
    }

    const EditingScope scope(L);
    buffer.replace(from, to, content, kind, time);
    return 0;
}

int BufferBinding::undo(lua_State* L) {
    haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    const EditingScope scope(L);
    lua::Stack::push(L, buffer.undo());
    return 1;
}

int BufferBinding::redo(lua_State* L) {
    haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    const EditingScope scope(L);
    lua::Stack::push(L, buffer.redo());
    return 1;
}

int BufferBinding::reset(lua_State* L) {
    haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    const auto content = lua::Stack::read<std::string_view>(L, 2);
    const EditingScope scope(L);
    buffer.reset(haylen::text::Document(content));
    return 0;
}

int BufferBinding::markSaved(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().markSaved();
    return 0;
}

int BufferBinding::beginGroup(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().beginGroup();
    return 0;
}

int BufferBinding::endGroup(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().endGroup();
    return 0;
}

int BufferBinding::breakGroup(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().breakGroup();
    return 0;
}

int BufferBinding::beginComposition(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().beginComposition();
    return 0;
}

int BufferBinding::endComposition(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).getHistory().endComposition();
    return 0;
}

int BufferBinding::completeSelection(lua_State* L) {
    lua::Userdata::check<haylen::text::Buffer>(L, 1).completeSelection(DocumentBinding::readSelection(L, 2));
    return 0;
}

// Listens with `on('change', function[, {owner}])`, called with `{changes, kind, source, before, after}` after every change of the text. A listener ends with its owner, and without one it takes the default owner or the buffer itself.
int BufferBinding::on(lua_State* L) {
    haylen::text::Buffer& buffer = lua::Userdata::check<haylen::text::Buffer>(L, 1);
    const auto name = lua::Stack::read<std::string_view>(L, 2);
    if (!haylen::core::EnumNames<Event>::fromName(name)) {
        throw std::runtime_error(std::format("The text buffer has no event \"{}\". Its only event is \"change\".", name));
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 3, 4, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::Connection connection = buffer.changed.connect([function = listener.function, main](const haylen::text::Buffer::Change& change) {
        notify(*function, main, change);
    }, {.owner = listener.lifetime});
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

double BufferBinding::now() noexcept {
    const auto elapsed = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration<double>(elapsed).count();
}

haylen::text::ChangeSet BufferBinding::readChanges(lua_State* L, std::size_t length) {
    lua::Table::requireType(L, "changes", LUA_TTABLE);
    const int list = lua_gettop(L);
    std::vector<haylen::text::ChangeSet::Change> changes;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        lua::Table::requireItemType(L, "changes", item, LUA_TTABLE);
        const lua::Options fields(L, -1, {kChangeFields});
        haylen::text::ChangeSet::Change change;
        fields.read("from", change.from);
        change.to = change.from;
        fields.read("to", change.to);
        fields.read("text", change.text);
        changes.push_back(std::move(change));
        lua_pop(L, 1);
    }

    return {length, std::move(changes)};
}

void BufferBinding::pushChanges(lua_State* L, const haylen::text::ChangeSet& changes) {
    lua_createtable(L, static_cast<int>(changes.getChanges().size()), 0);
    lua_Integer item = 1;
    for (const haylen::text::ChangeSet::Change& change : changes.getChanges()) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, change.from);
        lua_setfield(L, -2, "from");
        lua::Stack::push(L, change.to);
        lua_setfield(L, -2, "to");
        lua_pushlstring(L, change.text.data(), change.text.size());
        lua_setfield(L, -2, "text");
        lua_rawseti(L, -2, item++);
    }
}

// A change that a call of Lua makes runs its listeners on the thread of that call, and a failing listener reaches the error screen without keeping the other listeners from hearing the change.
void BufferBinding::notify(const lua::Owners::Function& function, lua_State* main, const haylen::text::Buffer::Change& change) {
    lua_State* state = editing != nullptr ? editing : main;
    // clang-format off
    lua::Runtime::runReporting(state, [&] {
        if (!function.push(state)) {
            return;
        }

        lua_createtable(state, 0, 5);
        pushChanges(state, change.transaction.changes);
        lua_setfield(state, -2, "changes");
        lua::Stack::push(state, change.transaction.kind);
        lua_setfield(state, -2, "kind");
        lua::Stack::push(state, change.source);
        lua_setfield(state, -2, "source");
        lua::Userdata::emplace<haylen::text::Document>(state, change.before);
        lua_setfield(state, -2, "before");
        lua::Userdata::emplace<haylen::text::Document>(state, change.after);
        lua_setfield(state, -2, "after");
        lua::Runtime::protectedCall(state, 1, 0);
    });
    // clang-format on
}

void BufferBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::text::Buffer>(L)
        .property("document", &lua::Binding::native<&document>)
        .property("text", &lua::Binding::native<&text>)
        .property("size", &lua::Binding::native<&size>)
        .property("lineCount", &lua::Binding::native<&lineCount>)
        .property("selection", &lua::Binding::native<&getSelection>, &lua::Binding::native<&setSelection>)
        .property("canUndo", &lua::Binding::native<&canUndo>)
        .property("canRedo", &lua::Binding::native<&canRedo>)
        .property("saved", &lua::Binding::native<&saved>)
        .property("revision", &lua::Binding::native<&revision>)
        .function("hasRevision", &lua::Binding::native<&hasRevision>)
        .function("noteMemory", &lua::Binding::native<&noteMemory>)
        .function("apply", &lua::Binding::native<&apply>)
        .function("replace", &lua::Binding::native<&replace>)
        .function("undo", &lua::Binding::native<&undo>)
        .function("redo", &lua::Binding::native<&redo>)
        .function("reset", &lua::Binding::native<&reset>)
        .function("markSaved", &lua::Binding::native<&markSaved>)
        .function("beginGroup", &lua::Binding::native<&beginGroup>)
        .function("endGroup", &lua::Binding::native<&endGroup>)
        .function("breakGroup", &lua::Binding::native<&breakGroup>)
        .function("beginComposition", &lua::Binding::native<&beginComposition>)
        .function("endComposition", &lua::Binding::native<&endComposition>)
        .function("completeSelection", &lua::Binding::native<&completeSelection>)
        .function("on", &lua::Binding::native<&on>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::text
