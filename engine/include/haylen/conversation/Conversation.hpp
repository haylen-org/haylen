#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/conversation/Expression.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::conversation {

// The graph of a branching conversation, read once from JSON and never changed: named nodes, each with steps that show lines, run commands of the app, set variables, jump to other nodes or run a kind of step that a plugin or the app adds, followed by choices or the next node. Every step and choice may have a condition. A line names its text by a key of the localization catalog, or holds the text itself, and a list of texts makes a variant that a seeded generator picks. `ConversationState` walks the graph.
class Conversation final {
  public:
    struct Step {
        enum class Kind : std::uint8_t {
            Line,
            Command,
            Set,
            Jump,
            Added,
        };

        Kind kind = Kind::Line;
        std::optional<Expression> condition;
        std::string speaker;
        std::vector<std::string> texts;
        std::vector<std::string> tags;
        std::string command;
        std::string type;
        core::Json arguments;
        std::vector<std::pair<std::string, Expression>> assignments;
        std::size_t target = 0;
    };

    struct Choice {
        std::string text;
        std::optional<Expression> condition;
        std::optional<std::size_t> next;
        bool once = false;
    };

    struct Node {
        std::string name;
        std::vector<Step> steps;
        std::vector<Choice> choices;
        std::optional<std::size_t> next;
    };

    // Reads a document `{"variables": {...}, "nodes": {...}}`, and throws `std::invalid_argument` with the sentence of `core::JsonReader` that names the document and the key of a mistake.
    [[nodiscard]] static Conversation parse(const core::JsonReader& document);

    [[nodiscard]] std::optional<std::size_t> findNode(std::string_view name) const;
    [[nodiscard]] const Node& getNode(std::size_t index) const noexcept {
        return nodes[index];
    }
    [[nodiscard]] const std::vector<Node>& getNodes() const noexcept {
        return nodes;
    }

    // The values that variables have before a conversation sets them.
    [[nodiscard]] const core::Json& getVariables() const noexcept {
        return variables;
    }

    // Every text of the lines and choices once, in order, which translators turn into the keys of a catalog.
    [[nodiscard]] std::vector<std::string> getTexts() const;

  private:
    static constexpr auto kLineKeys = std::to_array<std::string_view>({"if", "speaker", "text", "tags"});
    static constexpr auto kCommandKeys = std::to_array<std::string_view>({"if", "command", "arguments"});
    static constexpr auto kSetKeys = std::to_array<std::string_view>({"if", "set"});
    static constexpr auto kJumpKeys = std::to_array<std::string_view>({"if", "jump"});
    static constexpr auto kChoiceKeys = std::to_array<std::string_view>({"if", "text", "next", "once"});
    static constexpr auto kNodeKeys = std::to_array<std::string_view>({"steps", "choices", "next"});

    [[nodiscard]] Step readStep(const core::JsonReader& value) const;
    [[nodiscard]] Choice readChoice(const core::JsonReader& value) const;
    [[nodiscard]] std::optional<std::size_t> findTarget(const core::JsonReader& value, std::string_view key) const;
    [[nodiscard]] std::size_t readTarget(const core::JsonReader& value) const;
    [[nodiscard]] static std::vector<std::string> readTexts(const core::JsonReader& text);
    [[nodiscard]] static Expression readAssignment(const core::JsonReader& assigned);
    [[nodiscard]] static std::optional<Expression> readCondition(const core::JsonReader& value);

    std::vector<Node> nodes;
    std::unordered_map<std::string, std::size_t> indices;
    core::Json variables = core::Json::object();
};

} // namespace haylen::conversation
