#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/lua/Options.hpp"
#include "haylen/ui/LanguageProvider.hpp"
#include "runtime/Owners.hpp"
#include "toolkit/WeakReference.hpp"

namespace haylen::lua::ui {

// A provider of the language services of code editors whose functions a script gives `ui.addLanguageProvider`. Each function runs as a task of the owner of the provider with the table of a request and returns its answer or a promise of it, and `nil` answers nothing. A function that fails, or a promise that rejects, stops the app with its error.
class ScriptedLanguageProvider final : public haylen::ui::LanguageProvider {
  public:
    // The function of each service, in the order of the services, and the function that hears a cancelled request.
    using Functions = std::array<std::shared_ptr<lua::Owners::Function>, 6>;

    // An owner index of 0 means no owner.
    ScriptedLanguageProvider(lua_State* L, std::string providedLanguage, Functions serviceFunctions, std::shared_ptr<lua::Owners::Function> cancelFunction, Triggers typedTriggers, int ownerIndex);

    [[nodiscard]] bool offers(Service service) const override;
    [[nodiscard]] Triggers getTriggers() const override {
        return triggers;
    }

    void suggest(const Request& request, Answer<std::vector<Suggestion>> answer) override;
    void hover(const Request& request, Answer<std::optional<Hover>> answer) override;
    void signature(const Request& request, Answer<std::optional<Signature>> answer) override;
    void findActions(const Request& request, Answer<std::vector<Action>> answer) override;
    void format(const Request& request, Answer<std::vector<Edit>> answer) override;
    void diagnose(const Request& request, Answer<std::vector<Diagnostic>> answer) override;
    void cancel(std::uint64_t id) override;

  private:
    // Reads what the function of a request returned, at an index of the stack, and answers the request once.
    using Reader = std::function<void(lua_State* L, int index)>;

    static constexpr const char* kRequestType = "haylen.LanguageRequest";
    static constexpr lua_KContext kCalled = 0;
    static constexpr lua_KContext kAwaited = 1;
    static constexpr std::array<std::string_view, 5> kSuggestionFields{"label", "kind", "detail", "documentation", "insert"};
    static constexpr std::array<std::string_view, 5> kHoverFields{"text", "line", "column", "endLine", "endColumn"};
    static constexpr std::array<std::string_view, 4> kSignatureFields{"label", "parameters", "active", "documentation"};
    static constexpr std::array<std::string_view, 2> kActionFields{"title", "edits"};
    static constexpr std::array<std::string_view, 5> kEditFields{"line", "column", "endLine", "endColumn", "text"};
    static constexpr std::array<std::string_view, 5> kDiagnosticFields{"line", "from", "to", "severity", "message"};

    void run(Service service, const Request& request, Reader reader);
    static int call(lua_State* L);
    static int finish(lua_State* L, int status, lua_KContext context);
    static int collectReader(lua_State* L);
    static void pushRequest(lua_State* L, const Request& request);

    // Read the answers of the services, which raise an error that names the provider for a value of the wrong shape.
    [[nodiscard]] static std::vector<Suggestion> readSuggestions(lua_State* L, int index, std::string_view language);
    [[nodiscard]] static std::optional<Hover> readHover(lua_State* L, int index, std::string_view language);
    [[nodiscard]] static std::optional<Signature> readSignature(lua_State* L, int index, std::string_view language);
    [[nodiscard]] static std::vector<Action> readActions(lua_State* L, int index, std::string_view language);
    [[nodiscard]] static std::vector<Edit> readEdits(lua_State* L, int index, std::string_view language);
    [[nodiscard]] static std::vector<Diagnostic> readDiagnostics(lua_State* L, int index, std::string_view language);
    [[nodiscard]] static Position readPosition(const lua::Options& fields, const char* line, const char* column, std::string_view language);

    // Checks that the value at index is a list, or `nil` for an empty one, and returns its length.
    [[nodiscard]] static std::size_t requireList(lua_State* L, int index, std::string_view what, std::string_view language);
    [[noreturn]] static void fail(std::string_view language, std::string_view problem);

    lua_State* main;
    std::string language;
    Functions functions;
    std::shared_ptr<lua::Owners::Function> cancelled;
    Triggers triggers;
    std::shared_ptr<lua::WeakReference> owner;
};

} // namespace haylen::lua::ui
