#include "haylen/core/SimilarName.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <utility>
#include <vector>

namespace haylen::core {

SimilarName::SimilarName(std::string_view name) {
    if (name.size() <= kLongestName) {
        wanted = normalize(name);
        changes = wanted.size() / kLettersPerChange + 1;
    }
}

void SimilarName::offer(std::string_view candidate) {
    if (wanted.empty() || candidate.empty() || candidate.size() > kLongestName || candidate.starts_with("__")) {
        return;
    }

    // Tables of Lua list their names in no order, so the alphabet decides between two that are as close.
    const std::size_t count = countChanges(wanted, normalize(candidate));
    const bool sooner = count == changes && !closest.empty() && candidate < closest;
    if (count < changes || sooner) {
        closest = candidate;
        changes = count;
    }
}

std::string SimilarName::getQuestion() const {
    return closest.empty() ? std::string{} : std::format(" Did you mean \"{}\"?", closest);
}

std::string SimilarName::normalize(std::string_view name) {
    static constexpr std::array<std::string_view, 7> kVerbs{"get", "set", "is", "new", "add", "create", "make"};
    for (const std::string_view verb : kVerbs) {
        const bool leads = name.starts_with(verb) && name.size() > verb.size() && std::isupper(static_cast<unsigned char>(name[verb.size()])) != 0;
        if (leads) {
            name.remove_prefix(verb.size());
            break;
        }
    }

    std::string text(name);
    std::ranges::transform(text, text.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
    return text;
}

std::size_t SimilarName::countChanges(std::string_view from, std::string_view to) {
    std::vector<std::size_t> before(to.size() + 1);
    std::vector<std::size_t> last(to.size() + 1);
    std::vector<std::size_t> row(to.size() + 1);
    for (std::size_t column = 0; column <= to.size(); ++column) {
        last[column] = column;
    }

    for (std::size_t line = 1; line <= from.size(); ++line) {
        row[0] = line;
        for (std::size_t column = 1; column <= to.size(); ++column) {
            const bool same = from[line - 1] == to[column - 1];
            row[column] = std::min({last[column] + 1, row[column - 1] + 1, last[column - 1] + (same ? 0U : 1U)});

            const bool swapped = line > 1 && column > 1 && from[line - 1] == to[column - 2] && from[line - 2] == to[column - 1];
            if (swapped) {
                row[column] = std::min(row[column], before[column - 2] + 1);
            }
        }

        std::swap(before, last);
        std::swap(last, row);
    }

    return last[to.size()];
}

} // namespace haylen::core
