#pragma once

#include <pcre2.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/text/Search.hpp"

namespace haylen::text {

// A regular expression that searches the lines of a document through PCRE2, in its UTF-8 mode with the Unicode properties, so the case of every letter folds and `\w` and `\b` know every script. Each match runs within bounds of steps, depth and memory, so a pattern that backtracks without end stops with an error instead of holding the thread. Offsets are bytes of the subject, which is one line.
class Pattern final {
  public:
    // How many steps, nested backtracking points and kibibytes of memory one match of a line may take.
    static constexpr std::uint32_t kMatchLimit = 1000000;
    static constexpr std::uint32_t kDepthLimit = 10000;
    static constexpr std::uint32_t kHeapLimit = 8192;

    Pattern(std::string_view query, bool matchCase);

    // Finds the first match of at least one character that starts at `start` or after it, or with `anchored` only at it, in the line numbered `line`, which counts from 0.
    [[nodiscard]] std::optional<Search::Match> find(std::string_view subject, std::size_t start, bool anchored, std::size_t line);

    // The text of a group of the last match, or an empty one for a group that did not take part in it, which the group 0 is the whole match of.
    [[nodiscard]] std::string_view getGroup(std::string_view subject, std::size_t index) const noexcept;

    [[nodiscard]] std::size_t getGroupCount() const noexcept {
        return groups;
    }

  private:
    struct CodeRelease {
        void operator()(pcre2_code* value) const noexcept {
            pcre2_code_free(value);
        }
    };

    struct ContextRelease {
        void operator()(pcre2_match_context* value) const noexcept {
            pcre2_match_context_free(value);
        }
    };

    struct DataRelease {
        void operator()(pcre2_match_data* value) const noexcept {
            pcre2_match_data_free(value);
        }
    };

    [[nodiscard]] static bool isLimit(int status) noexcept;

    std::string query;
    std::unique_ptr<pcre2_code, CodeRelease> code;
    std::unique_ptr<pcre2_match_context, ContextRelease> context;
    std::unique_ptr<pcre2_match_data, DataRelease> data;
    std::size_t groups = 0;
};

} // namespace haylen::text
