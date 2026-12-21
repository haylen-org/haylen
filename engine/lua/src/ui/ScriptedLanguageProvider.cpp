#include "ui/ScriptedLanguageProvider.hpp"

#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Task.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua::ui {

ScriptedLanguageProvider::ScriptedLanguageProvider(lua_State* L, std::string providedLanguage, Functions serviceFunctions, std::shared_ptr<lua::Owners::Function> cancelFunction, Triggers typedTriggers, int ownerIndex) : main(lua::Runtime::getMainThread(L)), language(std::move(providedLanguage)), functions(std::move(serviceFunctions)), cancelled(std::move(cancelFunction)), triggers(std::move(typedTriggers)), owner(ownerIndex != 0 ? std::make_shared<lua::WeakReference>(L, ownerIndex) : nullptr) {}

bool ScriptedLanguageProvider::offers(Service service) const {
    return functions[static_cast<std::size_t>(service)] != nullptr;
}

void ScriptedLanguageProvider::suggest(const Request& request, Answer<std::vector<Suggestion>> answer) {
    // clang-format off
    run(Service::Suggestions, request, [language = language, answer = std::move(answer)](lua_State* L, int index) {
        answer(readSuggestions(L, index, language));
    });
    // clang-format on
}

void ScriptedLanguageProvider::hover(const Request& request, Answer<std::optional<Hover>> answer) {
    // clang-format off
    run(Service::Hover, request, [language = language, answer = std::move(answer)](lua_State* L, int index) {
        answer(readHover(L, index, language));
    });
    // clang-format on
}

void ScriptedLanguageProvider::signature(const Request& request, Answer<std::optional<Signature>> answer) {
    // clang-format off
    run(Service::Signature, request, [language = language, answer = std::move(answer)](lua_State* L, int index) {
        answer(readSignature(L, index, language));
    });
    // clang-format on
}

void ScriptedLanguageProvider::findActions(const Request& request, Answer<std::vector<Action>> answer) {
    // clang-format off
    run(Service::Actions, request, [language = language, answer = std::move(answer)](lua_State* L, int index) {
        answer(readActions(L, index, language));
    });
    // clang-format on
}

void ScriptedLanguageProvider::format(const Request& request, Answer<std::vector<Edit>> answer) {
    // clang-format off
    run(Service::Formatting, request, [language = language, answer = std::move(answer)](lua_State* L, int index) {
        answer(readEdits(L, index, language));
    });
    // clang-format on
}

void ScriptedLanguageProvider::diagnose(const Request& request, Answer<std::vector<Diagnostic>> answer) {
    // clang-format off
    run(Service::Diagnostics, request, [language = language, answer = std::move(answer)](lua_State* L, int index) {
        answer(readDiagnostics(L, index, language));
    });
    // clang-format on
}

// The function hears the id of a request that the editor no longer wants, so it may stop the work of that request.
void ScriptedLanguageProvider::cancel(std::uint64_t id) {
    lua_State* L = main;
    const lua::StackScope scope(L);
    if (!cancelled || !cancelled->push(L)) {
        return;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(id));
    lua::Runtime::protectedCall(L, 1, 0);
}

// The reader rides on the closure that the task runs and holds only the answer and the name of the language, so a task that outlives the provider still answers the editor, which drops an answer it no longer waits for.
void ScriptedLanguageProvider::run(Service service, const Request& request, Reader reader) {
    lua_State* L = main;
    const lua::StackScope scope(L);
    int ownerIndex = 0;
    if (owner) {
        if (!owner->push(L)) {
            return;
        }

        ownerIndex = lua_gettop(L);
    }

    new (lua_newuserdatauv(L, sizeof(Reader), 0)) Reader(std::move(reader));
    if (lua::Userdata::newMetatable(L, kRequestType)) {
        lua_pushcfunction(L, &collectReader);
        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);
    lua_pushcclosure(L, &call, 1);
    const int runner = lua_gettop(L);
    if (!functions[static_cast<std::size_t>(service)]->push(L)) {
        return;
    }

    pushRequest(L, request);
    lua_State* state = main;

    // clang-format off
    lua::Task::start(L, runner, 2, ownerIndex, [state](const std::optional<haylen::core::AppError>& error) {
        if (error) {
            lua::Runtime::reportError(state, *error);
        }
    });
    // clang-format on
}

int ScriptedLanguageProvider::call(lua_State* L) {
    lua_callk(L, 1, 1, kCalled, &finish);
    return finish(L, LUA_OK, kCalled);
}

// Runs once the function returned, and again once a promise it returned settled, with its value and the reason it failed.
int ScriptedLanguageProvider::finish(lua_State* L, int, lua_KContext context) {
    if (context == kCalled && lua::Promise::isPromise(L, -1)) {
        lua_getfield(L, -1, "await");
        lua_insert(L, -2);
        lua_callk(L, 1, 2, kAwaited, &finish);
        return finish(L, LUA_OK, kAwaited);
    }

    if (context == kAwaited) {
        if (!lua_isnil(L, -1)) {
            return lua_error(L);
        }

        lua_pop(L, 1);
    }

    // clang-format off
    return lua::Binding::guarded(L, [L] {
        const Reader& reader = *static_cast<const Reader*>(lua_touserdata(L, lua_upvalueindex(1)));
        reader(L, lua_gettop(L));
        return 0;
    });
    // clang-format on
}

int ScriptedLanguageProvider::collectReader(lua_State* L) {
    static_cast<Reader*>(lua_touserdata(L, 1))->~Reader();
    lua_pushnil(L);
    lua_setmetatable(L, 1);
    return 0;
}

// The request reaches the function as `{id, revision, document, language, text, line, column, endLine, endColumn, trigger}`, its places counted from one.
void ScriptedLanguageProvider::pushRequest(lua_State* L, const Request& request) {
    lua_createtable(L, 0, 10);
    lua_pushinteger(L, static_cast<lua_Integer>(request.id));
    lua_setfield(L, -2, "id");
    lua_pushinteger(L, static_cast<lua_Integer>(request.revision));
    lua_setfield(L, -2, "revision");
    lua::Stack::push(L, request.document);
    lua_setfield(L, -2, "document");
    lua::Stack::push(L, request.language);
    lua_setfield(L, -2, "language");
    lua::Stack::push(L, request.text.getText());
    lua_setfield(L, -2, "text");
    lua_pushinteger(L, static_cast<lua_Integer>(request.position.line));
    lua_setfield(L, -2, "line");
    lua_pushinteger(L, static_cast<lua_Integer>(request.position.column));
    lua_setfield(L, -2, "column");
    lua_pushinteger(L, static_cast<lua_Integer>(request.end.line));
    lua_setfield(L, -2, "endLine");
    lua_pushinteger(L, static_cast<lua_Integer>(request.end.column));
    lua_setfield(L, -2, "endColumn");
    if (request.trigger) {
        std::string trigger;
        core::Utf8::append(trigger, *request.trigger);
        lua::Stack::push(L, trigger);
        lua_setfield(L, -2, "trigger");
    }
}

std::vector<haylen::ui::LanguageProvider::Suggestion> ScriptedLanguageProvider::readSuggestions(lua_State* L, int index, std::string_view language) {
    std::vector<Suggestion> suggestions;
    const std::size_t count = requireList(L, index, "a list of suggestions", language);
    suggestions.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        const lua::Options fields(L, lua_gettop(L), {kSuggestionFields});
        Suggestion suggestion;
        fields.read("label", suggestion.label);
        fields.read("kind", suggestion.kind);
        fields.read("detail", suggestion.detail);
        fields.read("documentation", suggestion.documentation);
        fields.read("insert", suggestion.insert);
        if (suggestion.label.empty()) {
            fail(language, "gives a suggestion without a \"label\". Give every suggestion the text that the list shows");
        }

        suggestions.push_back(std::move(suggestion));
        lua_pop(L, 1);
    }

    return suggestions;
}

std::optional<haylen::ui::LanguageProvider::Hover> ScriptedLanguageProvider::readHover(lua_State* L, int index, std::string_view language) {
    if (lua_isnil(L, index)) {
        return std::nullopt;
    }

    if (!lua_istable(L, index)) {
        fail(language, "must answer a hint with a table such as {text = 'The name of the player.'} or nil");
    }

    const lua::Options fields(L, index, {kHoverFields});
    Hover hint;
    fields.read("text", hint.text);
    lua_getfield(L, index, "line");
    const bool ranged = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (ranged) {
        hint.from = readPosition(fields, "line", "column", language);
        hint.to = readPosition(fields, "endLine", "endColumn", language);
    }

    return hint;
}

// The active parameter counts from one in Lua, as every list of Lua does.
std::optional<haylen::ui::LanguageProvider::Signature> ScriptedLanguageProvider::readSignature(lua_State* L, int index, std::string_view language) {
    if (lua_isnil(L, index)) {
        return std::nullopt;
    }

    if (!lua_istable(L, index)) {
        fail(language, "must answer a signature with a table such as {label = 'move(x, y)', parameters = {'x', 'y'}, active = 1} or nil");
    }

    const lua::Options fields(L, index, {kSignatureFields});
    Signature call;
    std::size_t active = 1;
    fields.read("label", call.label);
    fields.read("parameters", call.parameters);
    fields.read("active", active);
    fields.read("documentation", call.documentation);
    if (active < 1 || (!call.parameters.empty() && active > call.parameters.size())) {
        fail(language, "gives an \"active\" parameter outside its \"parameters\". Count the active parameter from 1");
    }

    call.active = active - 1;
    return call;
}

std::vector<haylen::ui::LanguageProvider::Action> ScriptedLanguageProvider::readActions(lua_State* L, int index, std::string_view language) {
    std::vector<Action> actions;
    const std::size_t count = requireList(L, index, "a list of code actions", language);
    actions.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        const int table = lua_gettop(L);
        const lua::Options fields(L, table, {kActionFields});
        Action action;
        fields.read("title", action.title);
        if (action.title.empty()) {
            fail(language, "gives a code action without a \"title\". Give every action the text that the list shows");
        }

        lua_getfield(L, table, "edits");
        action.edits = readEdits(L, lua_gettop(L), language);
        actions.push_back(std::move(action));
        lua_pop(L, 2);
    }

    return actions;
}

std::vector<haylen::ui::LanguageProvider::Edit> ScriptedLanguageProvider::readEdits(lua_State* L, int index, std::string_view language) {
    std::vector<Edit> edits;
    const std::size_t count = requireList(L, index, "a list of edits", language);
    edits.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        const lua::Options fields(L, lua_gettop(L), {kEditFields});
        Edit edit;
        edit.from = readPosition(fields, "line", "column", language);
        edit.to = readPosition(fields, "endLine", "endColumn", language);
        fields.read("text", edit.text);
        edits.push_back(std::move(edit));
        lua_pop(L, 1);
    }

    return edits;
}

std::vector<haylen::ui::LanguageProvider::Diagnostic> ScriptedLanguageProvider::readDiagnostics(lua_State* L, int index, std::string_view language) {
    std::vector<Diagnostic> diagnostics;
    const std::size_t count = requireList(L, index, "a list of diagnostics", language);
    diagnostics.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        const lua::Options fields(L, lua_gettop(L), {kDiagnosticFields});
        Diagnostic diagnostic;
        fields.read("line", diagnostic.line);
        fields.read("from", diagnostic.from);
        fields.read("to", diagnostic.to);
        fields.read("severity", diagnostic.severity);
        fields.read("message", diagnostic.message);
        if (diagnostic.line < 1 || diagnostic.to < diagnostic.from || (diagnostic.from == 0) != (diagnostic.to == 0)) {
            fail(language, "gives a diagnostic without a \"line\" from 1, or with \"from\" and \"to\" that are not both columns from 1 with \"to\" from \"from\" on");
        }

        diagnostics.push_back(std::move(diagnostic));
        lua_pop(L, 1);
    }

    return diagnostics;
}

haylen::ui::LanguageProvider::Position ScriptedLanguageProvider::readPosition(const lua::Options& fields, const char* line, const char* column, std::string_view language) {
    Position position{.line = 0, .column = 0};
    fields.read(line, position.line);
    fields.read(column, position.column);
    if (position.line < 1 || position.column < 1) {
        fail(language, std::string("gives a place without \"") + line + "\" and \"" + column + "\", each a whole number from 1");
    }

    return position;
}

std::size_t ScriptedLanguageProvider::requireList(lua_State* L, int index, std::string_view what, std::string_view language) {
    if (lua_isnil(L, index)) {
        return 0;
    }

    if (!lua_istable(L, index)) {
        fail(language, "must answer with " + std::string(what) + " or nil");
    }

    return static_cast<std::size_t>(lua_rawlen(L, index));
}

void ScriptedLanguageProvider::fail(std::string_view language, std::string_view problem) {
    throw std::invalid_argument("The language provider of \"" + std::string(language) + "\" " + std::string(problem) + ".");
}

} // namespace haylen::lua::ui
