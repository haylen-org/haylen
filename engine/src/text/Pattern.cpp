#include "text/Pattern.hpp"

#include <new>
#include <stdexcept>

namespace haylen::text {

// Every option of the pattern reads it as UTF-8 with the Unicode properties, and without `matchCase` its letters compare by their case folding.
Pattern::Pattern(std::string_view text, bool matchCase) : query(text) {
    const std::uint32_t options = matchCase ? PCRE2_UTF | PCRE2_UCP : PCRE2_UTF | PCRE2_UCP | PCRE2_CASELESS;
    int error = 0;
    PCRE2_SIZE offset = 0;
    code.reset(pcre2_compile(reinterpret_cast<PCRE2_SPTR>(text.data()), text.size(), options, &error, &offset, nullptr));
    if (!code) {
        throw std::invalid_argument("The search \"" + query + "\" is not a valid regular expression.");
    }

    context.reset(pcre2_match_context_create(nullptr));
    data.reset(pcre2_match_data_create_from_pattern(code.get(), nullptr));
    if (!context || !data) {
        throw std::bad_alloc();
    }

    pcre2_set_match_limit(context.get(), kMatchLimit);
    pcre2_set_depth_limit(context.get(), kDepthLimit);
    pcre2_set_heap_limit(context.get(), kHeapLimit);
    groups = pcre2_get_ovector_count(data.get());
}

// A match of no characters counts for nothing, so the pattern looks on for one that holds a character.
std::optional<Search::Match> Pattern::find(std::string_view subject, std::size_t start, bool anchored, std::size_t line) {
    const std::uint32_t options = anchored ? PCRE2_NOTEMPTY | PCRE2_ANCHORED : PCRE2_NOTEMPTY;
    const int status = pcre2_match(code.get(), reinterpret_cast<PCRE2_SPTR>(subject.data()), subject.size(), start, options, data.get(), context.get());
    if (status == PCRE2_ERROR_NOMATCH) {
        return std::nullopt;
    }

    if (isLimit(status)) {
        throw std::invalid_argument("The search \"" + query + "\" is a regular expression that needs more work than a search allows on line " + std::to_string(line + 1) + " of the text.");
    }

    if (status < 0) {
        throw std::invalid_argument("The search \"" + query + "\" could not read line " + std::to_string(line + 1) + " of the text.");
    }

    const PCRE2_SIZE* ends = pcre2_get_ovector_pointer(data.get());
    return Search::Match{.from = ends[0], .to = ends[1]};
}

std::string_view Pattern::getGroup(std::string_view subject, std::size_t index) const noexcept {
    if (index >= groups) {
        return {};
    }

    const PCRE2_SIZE* ends = pcre2_get_ovector_pointer(data.get());
    const PCRE2_SIZE from = ends[2 * index];
    const PCRE2_SIZE to = ends[(2 * index) + 1];
    if (from == PCRE2_UNSET || to < from) {
        return {};
    }

    return subject.substr(from, to - from);
}

bool Pattern::isLimit(int status) noexcept {
    return status == PCRE2_ERROR_MATCHLIMIT || status == PCRE2_ERROR_DEPTHLIMIT || status == PCRE2_ERROR_HEAPLIMIT || status == PCRE2_ERROR_NOMEMORY;
}

} // namespace haylen::text
