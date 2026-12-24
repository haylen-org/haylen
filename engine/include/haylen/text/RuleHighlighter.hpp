#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "haylen/core/ScopedConnection.hpp"
#include "haylen/text/Buffer.hpp"
#include "haylen/text/HighlightRules.hpp"
#include "haylen/text/RangeSet.hpp"

namespace haylen::text {

// Highlights a document by the rules of its language, as tokens whose values are the places of their names in the rules. It keeps the state at the end of every line, such as an open comment, so after an edit it highlights from the first line that changed until a line ends in the state it ended in before and then goes on with the lines that waited before the edit, and it works within a time budget each frame, so a long text never holds a frame up. It follows the edits of a buffer by itself, which must outlive it, or the edits that its owner hands it, such as those of an editor. An edit inside one line allocates nothing once the highlighter has room for the tokens of that line.
class RuleHighlighter final {
  public:
    RuleHighlighter(std::shared_ptr<const HighlightRules> highlightRules, const Document& text);
    RuleHighlighter(std::shared_ptr<const HighlightRules> highlightRules, Buffer& text);

    RuleHighlighter(const RuleHighlighter&) = delete;
    RuleHighlighter& operator=(const RuleHighlighter&) = delete;

    [[nodiscard]] const HighlightRules& getRules() const noexcept;
    [[nodiscard]] const Document& getDocument() const noexcept;
    [[nodiscard]] const RangeSet& getTokens() const noexcept;

    // Takes the changes that made the document from the one it highlights, so the lines they touched wait to be highlighted again.
    void edit(const ChangeSet& changes, const Document& after);

    // Highlights another document from its first line, as a document that replaces the one shown does.
    void reset(const Document& text);

    // Highlights the lines that wait until the budget runs out, and tells whether every line is highlighted.
    bool update(std::chrono::nanoseconds budget);
    [[nodiscard]] bool isDone() const noexcept;

    // Whether a region of the rules, such as a long comment, is open at the end of a line, counted from zero, once the line is highlighted.
    [[nodiscard]] bool isRegionOpen(std::size_t line) const noexcept;

    // Appends the tokens of a line, counted from zero, to the list.
    void findTokens(std::size_t line, std::vector<RangeSet::Range>& found) const;

  private:
    // A region that is open at the end of a line, with the region that holds it and the length of the run of its level.
    struct State {
        std::uint32_t parent = 0;
        std::uint32_t region = 0;
        std::uint32_t level = 0;
        std::uint32_t depth = 0;
    };

    // The lines that wait from the first one until one from the stop on ends in the state it ended in before.
    struct Waiting {
        std::size_t first = 0;
        std::size_t stop = 0;
    };

    struct Match {
        std::size_t length = 0;
        std::uint32_t level = 0;
    };

    static constexpr std::uint32_t kRoot = 0;
    static constexpr std::uint32_t kUnknown = 0xFFFFFFFFU;
    static constexpr std::uint32_t kMaxDepth = 32;
    static constexpr std::size_t kLinesPerCheck = 16;

    // Joins the stretches that reach each other, in the order of their lines.
    void joinWaiting();

    [[nodiscard]] static std::size_t mapLine(std::size_t line, std::size_t firstLine, std::size_t lastBefore, std::size_t lastAfter) noexcept;
    [[nodiscard]] static std::size_t getCharacterEnd(std::string_view line, std::size_t index) noexcept;
    [[nodiscard]] std::uint32_t highlightLine(std::string_view line, std::size_t offset, std::uint32_t state);
    [[nodiscard]] std::size_t scanRoot(std::string_view line, std::size_t position, std::size_t offset, std::uint32_t& state);
    [[nodiscard]] std::size_t scanRegion(std::string_view line, std::size_t position, std::size_t offset, std::uint32_t& state);
    [[nodiscard]] std::uint32_t enter(std::uint32_t parent, std::uint32_t region, std::uint32_t level);
    [[nodiscard]] std::optional<Match> matchBegin(const HighlightRules::Region& region, std::string_view text) const noexcept;
    [[nodiscard]] std::optional<std::size_t> matchEnd(const HighlightRules::Region& region, std::string_view text, std::uint32_t level) const noexcept;
    void emit(std::size_t from, std::size_t to, std::uint32_t token);

    std::shared_ptr<const HighlightRules> rules;
    Document document;
    core::ScopedConnection connection;
    RangeSet tokens;
    std::vector<std::uint32_t> endStates;

    // The stretches of lines that wait to be highlighted, in the order of their lines, which never touch each other.
    std::vector<Waiting> waiting;
    std::vector<State> states;
    std::unordered_map<std::uint64_t, std::uint32_t> stateIds;
    std::string lineText;
    std::vector<RangeSet::Range> lineTokens;
    std::size_t regionTokens = 0;
};

} // namespace haylen::text
