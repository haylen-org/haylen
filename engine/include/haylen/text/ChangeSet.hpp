#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/text/Document.hpp"

namespace haylen::text {

// The changes of one edit of a document: ranges of the document before the edit, sorted and apart, each replaced by a text. A change set maps positions from the document before it to the document after it, composes with the change set that follows it into one, and inverts into the change set that takes the edit back. Positions are byte offsets.
class ChangeSet final {
  public:
    struct Change {
        std::size_t from = 0;
        std::size_t to = 0;
        std::string text{};

        friend bool operator==(const Change&, const Change&) = default;
    };

    // Where a position that an insertion lands on goes: before the inserted text or after it.
    enum class Side : std::uint8_t {
        Before,
        After,
    };

    // The changes of nothing in a document of the length, which change nothing.
    explicit ChangeSet(std::size_t documentLength = 0);

    // Changes ranges of a document of the length. The ranges must be sorted and apart, and changes that touch join into one.
    ChangeSet(std::size_t documentLength, std::vector<Change> list);

    [[nodiscard]] std::size_t getLength() const noexcept;
    [[nodiscard]] std::size_t getNewLength() const noexcept;
    [[nodiscard]] const std::vector<Change>& getChanges() const noexcept;
    [[nodiscard]] bool empty() const noexcept;

    // Maps a position of the document before the changes to the document after them. A position inside a replaced range goes to the side of the text that replaced it, and the end of a replaced range goes after it.
    [[nodiscard]] std::size_t map(std::size_t position, Side side = Side::After) const noexcept;

    // Applies the changes to a document of their length.
    [[nodiscard]] Document apply(const Document& document) const;

    // Returns the changes that take these changes back, made from the document they apply to.
    [[nodiscard]] ChangeSet invert(const Document& before) const;

    // Returns one change set that does these changes and then the next ones, which apply to the document after these.
    [[nodiscard]] ChangeSet compose(const ChangeSet& next) const;

    friend bool operator==(const ChangeSet&, const ChangeSet&) = default;

  private:
    // One step of a walk through the document: keep bytes, delete bytes or insert text.
    struct Step {
        enum class Kind : std::uint8_t {
            Keep,
            Delete,
            Insert,
        };

        Kind kind = Kind::Keep;
        std::size_t length = 0;
        std::string_view text;
    };

    [[nodiscard]] static Change& openChange(std::vector<Change>& composed, std::size_t position);
    [[nodiscard]] std::vector<Step> getSteps() const;
    void requireLength(const Document& document) const;

    std::size_t length = 0;
    std::size_t newLength = 0;
    std::vector<Change> changes;
};

} // namespace haylen::text
