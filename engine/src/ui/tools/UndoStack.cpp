#include "ui/tools/UndoStack.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::ui {

UndoStack::UndoStack(std::size_t limit) noexcept : maximum(limit) {}

void UndoStack::push(std::unique_ptr<Edit> edit) {
    if (!edit) {
        throw std::invalid_argument("An edit of the undo stack needs a value.");
    }

    edit->apply();
    undone.clear();

    const std::uint64_t key = edit->getMergeKey();
    if (merging && key != 0 && !done.empty() && done.back()->getMergeKey() == key && done.back()->merge(*edit)) {
        return;
    }

    done.push_back(std::move(edit));
    merging = true;
    if (done.size() > maximum) {
        done.pop_front();
    }
}

void UndoStack::breakMerge() noexcept {
    merging = false;
}

bool UndoStack::undo() {
    if (done.empty()) {
        return false;
    }

    done.back()->revert();
    undone.push_back(std::move(done.back()));
    done.pop_back();
    merging = false;
    return true;
}

bool UndoStack::redo() {
    if (undone.empty()) {
        return false;
    }

    undone.back()->apply();
    done.push_back(std::move(undone.back()));
    undone.pop_back();
    merging = false;
    return true;
}

void UndoStack::clear() noexcept {
    done.clear();
    undone.clear();
    merging = false;
}

} // namespace haylen::ui
