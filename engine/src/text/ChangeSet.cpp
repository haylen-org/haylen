#include "haylen/text/ChangeSet.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::text {

ChangeSet::ChangeSet(std::size_t documentLength) : length(documentLength), newLength(documentLength) {}

ChangeSet::ChangeSet(std::size_t documentLength, std::vector<Change> list) : length(documentLength), newLength(documentLength) {
    for (Change& change : list) {
        if (change.from > change.to || change.to > length) {
            throw std::out_of_range(std::format("The change from {} to {} lies outside the document of {} bytes.", change.from, change.to, length));
        }

        if (!changes.empty() && change.from < changes.back().to) {
            throw std::invalid_argument(std::format("The change from {} to {} overlaps the change before it. Give the changes sorted and apart.", change.from, change.to));
        }

        if (change.from == change.to && change.text.empty()) {
            continue;
        }

        newLength = newLength + change.text.size() - (change.to - change.from);
        if (!changes.empty() && change.from == changes.back().to) {
            changes.back().to = change.to;
            changes.back().text += change.text;
            continue;
        }

        changes.push_back(std::move(change));
    }
}

std::size_t ChangeSet::getLength() const noexcept {
    return length;
}

std::size_t ChangeSet::getNewLength() const noexcept {
    return newLength;
}

const std::vector<ChangeSet::Change>& ChangeSet::getChanges() const noexcept {
    return changes;
}

bool ChangeSet::empty() const noexcept {
    return changes.empty();
}

// The shift wraps around for changes that shrink the text, which the arithmetic of unsigned sizes undoes once the position is added.
std::size_t ChangeSet::map(std::size_t position, Side side) const noexcept {
    std::size_t shift = 0;
    for (const Change& change : changes) {
        if (position < change.from) {
            break;
        }

        const std::size_t start = change.from + shift;
        if (change.from == change.to && position == change.from) {
            return side == Side::Before ? start : start + change.text.size();
        }

        if (position > change.to) {
            shift = shift + change.text.size() - (change.to - change.from);
            continue;
        }

        const bool after = side == Side::After || position == change.to;
        return after ? start + change.text.size() : start;
    }

    return position + shift;
}

Document ChangeSet::apply(const Document& document) const {
    requireLength(document);
    Document result = document;
    for (auto change = changes.rbegin(); change != changes.rend(); ++change) {
        result = result.replace(change->from, change->to, change->text);
    }

    return result;
}

ChangeSet ChangeSet::invert(const Document& before) const {
    requireLength(before);
    std::vector<Change> inverted;
    inverted.reserve(changes.size());
    std::size_t shift = 0;
    for (const Change& change : changes) {
        const std::size_t from = change.from + shift;
        inverted.push_back({.from = from, .to = from + change.text.size(), .text = before.getText(change.from, change.to)});
        shift = shift + change.text.size() - (change.to - change.from);
    }

    return {newLength, std::move(inverted)};
}

// The walk pairs the steps of both change sets: what these changes delete stays deleted, what the next ones insert stays inserted, and the rest runs through both, where text these changes insert and the next ones delete cancels out.
ChangeSet ChangeSet::compose(const ChangeSet& next) const {
    if (next.length != newLength) {
        throw std::invalid_argument(std::format("The next changes apply to a document of {} bytes, and these changes leave {} bytes.", next.length, newLength));
    }

    std::vector<Step> first = getSteps();
    std::vector<Step> second = next.getSteps();
    std::vector<Change> composed;
    std::size_t position = 0;
    std::size_t firstIndex = 0;
    std::size_t secondIndex = 0;
    while (firstIndex < first.size() || secondIndex < second.size()) {
        if (firstIndex < first.size() && first[firstIndex].kind == Step::Kind::Delete) {
            Change& deleted = openChange(composed, position);
            position += first[firstIndex].length;
            deleted.to = position;
            ++firstIndex;
            continue;
        }

        if (secondIndex < second.size() && second[secondIndex].kind == Step::Kind::Insert) {
            openChange(composed, position).text += second[secondIndex].text;
            ++secondIndex;
            continue;
        }

        if (firstIndex == first.size() || secondIndex == second.size()) {
            throw std::logic_error("Two change sets of matching lengths ran out of steps apart.");
        }

        Step& through = first[firstIndex];
        Step& after = second[secondIndex];
        const std::size_t span = std::min(through.length, after.length);
        if (through.kind == Step::Kind::Keep && after.kind == Step::Kind::Keep) {
            position += span;
        } else if (through.kind == Step::Kind::Keep) {
            Change& deleted = openChange(composed, position);
            position += span;
            deleted.to = position;
        } else if (after.kind == Step::Kind::Keep) {
            openChange(composed, position).text += through.text.substr(0, span);
        }

        through.length -= span;
        after.length -= span;
        if (through.kind == Step::Kind::Insert) {
            through.text.remove_prefix(span);
        }

        firstIndex += through.length == 0 ? 1U : 0U;
        secondIndex += after.length == 0 ? 1U : 0U;
    }

    return {length, std::move(composed)};
}

// Returns the change that ends at the position, or a new one that starts there, so steps at one place join into one change.
ChangeSet::Change& ChangeSet::openChange(std::vector<Change>& composed, std::size_t position) {
    if (composed.empty() || composed.back().to != position) {
        composed.push_back({.from = position, .to = position, .text = {}});
    }

    return composed.back();
}

std::vector<ChangeSet::Step> ChangeSet::getSteps() const {
    std::vector<Step> steps;
    steps.reserve(changes.size() * 3 + 1);
    std::size_t position = 0;
    for (const Change& change : changes) {
        if (change.from > position) {
            steps.push_back({.kind = Step::Kind::Keep, .length = change.from - position, .text = {}});
        }

        if (change.to > change.from) {
            steps.push_back({.kind = Step::Kind::Delete, .length = change.to - change.from, .text = {}});
        }

        if (!change.text.empty()) {
            steps.push_back({.kind = Step::Kind::Insert, .length = change.text.size(), .text = change.text});
        }

        position = change.to;
    }

    if (length > position) {
        steps.push_back({.kind = Step::Kind::Keep, .length = length - position, .text = {}});
    }

    return steps;
}

void ChangeSet::requireLength(const Document& document) const {
    if (document.size() != length) {
        throw std::invalid_argument(std::format("The changes apply to a document of {} bytes, and the document holds {} bytes.", length, document.size()));
    }
}

} // namespace haylen::text
