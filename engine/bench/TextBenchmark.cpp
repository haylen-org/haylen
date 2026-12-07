#include <chrono>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "haylen/text/Buffer.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/HighlightRules.hpp"
#include "haylen/text/LineHeights.hpp"
#include "haylen/text/RuleHighlighter.hpp"
#include "haylen/text/Search.hpp"

namespace haylen::bench {

// Times the text documents of editors on a Lua file of 100 thousand lines: typing in its middle, finding lines and offsets, highlighting it whole and again after an edit, searching it and placing the lines of a view.
class TextBenchmark final {
  public:
    static int run() {
        const std::string source = buildSource();
        std::printf("%-56s %12s %8s\n", "Scene", "Average ms", "Runs");

        // clang-format off
        measure("Load a document of 100 thousand lines", 20, [&source] {
            const text::Document document(source);
            (void)document.getLineCount();
        });
        // clang-format on

        text::Buffer buffer{text::Document(source)};
        const std::size_t middle = buffer.getDocument().getLineStart(kLines / 2);
        double time = 0.0;
        // clang-format off
        measure("Type a character in the middle", 5000, [&buffer, middle, &time] {
            time += 0.01;
            buffer.replace(middle, middle, "x", text::Transaction::Kind::Typing, time);
        });
        // clang-format on

        const text::Document document(source);
        std::size_t sink = 0;
        // clang-format off
        measure("Find 10 thousand lines and the lines of their offsets", 200, [&document, &sink] {
            for (std::size_t step = 0; step < 10000; ++step) {
                const std::size_t line = (step * 7919) % kLines;
                const std::size_t start = document.getLineStart(line);
                sink += document.getLineOf(start + 3);
            }
        });
        // clang-format on

        const auto rules = std::make_shared<const text::HighlightRules>(text::HighlightRules::getBuiltIn("lua"));
        // clang-format off
        measure("Highlight 100 thousand lines of Lua", 5, [&rules, &source] {
            text::Buffer fresh{text::Document(source)};
            text::RuleHighlighter highlighter(rules, fresh);
            (void)highlighter.update(std::chrono::hours(1));
        });
        // clang-format on

        text::Buffer edited{text::Document(source)};
        text::RuleHighlighter highlighter(rules, edited);
        (void)highlighter.update(std::chrono::hours(1));
        const std::size_t editAt = edited.getDocument().getLineStart(kLines / 2);
        // clang-format off
        measure("Highlight again after typing in the middle", 2000, [&edited, &highlighter, editAt] {
            edited.replace(editAt, editAt, "y");
            (void)highlighter.update(std::chrono::hours(1));
        });
        // clang-format on

        std::vector<text::Search::Match> matches;
        // clang-format off
        measure("Find every whole word in 100 thousand lines", 20, [&document, &matches] {
            matches.clear();
            (void)text::Search::findAll(document, "value", {.wholeWord = true}, matches);
        });
        // clang-format on

        text::LineHeights heights(18.0F, kLines);
        for (std::size_t line = 0; line < kLines; line += 3) {
            heights.set(line, 36.0F);
        }

        // clang-format off
        measure("Find 10 thousand lines of a view by their tops", 200, [&heights, &sink] {
            const double total = heights.getTotal();
            for (std::size_t step = 0; step < 10000; ++step) {
                const double top = total * static_cast<double>((step * 7919) % 10000) / 10000.0;
                sink += heights.findLine(top);
            }
        });
        // clang-format on

        measure("Insert and remove 100 lines in a view", 2000, [&heights] { heights.splice(kLines / 2, 100, 100); });
        std::printf("%zu matches, checksum %zu\n", matches.size(), sink);
        return 0;
    }

  private:
    static constexpr std::size_t kLines = 100000;

    static void measure(const char* name, int runs, const std::function<void()>& work) {
        work();
        const auto start = std::chrono::steady_clock::now();
        for (int run = 0; run < runs; ++run) {
            work();
        }

        const double total = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::printf("%-56s %12.4f %8d\n", name, total / runs, runs);
    }

    // Lua with functions, strings, numbers, line comments and long comments that span lines, the mix of a real module.
    [[nodiscard]] static std::string buildSource() {
        std::string source;
        for (std::size_t line = 0; line < kLines; ++line) {
            switch (line % 10) {
                case 0:
                    source += "local function update" + std::to_string(line) + "(self, value)\n";
                    break;
                case 1:
                    source += "    -- Moves the value toward its target.\n";
                    break;
                case 2:
                    source += "    local next = value * 0.5 + self.offset[\"x\"] - 12\n";
                    break;
                case 3:
                    source += "    --[[ A long comment\n";
                    break;
                case 4:
                    source += "    that spans two lines. ]]\n";
                    break;
                case 5:
                    source += "    if next > 100 and not self.locked then\n";
                    break;
                case 6:
                    source += "        print('The value is ' .. tostring(next))\n";
                    break;
                case 7:
                    source += "    end\n";
                    break;
                case 8:
                    source += "    return next\n";
                    break;
                default:
                    source += "end\n";
                    break;
            }
        }

        source.pop_back();
        return source;
    }
};

} // namespace haylen::bench

int main() {
    return haylen::bench::TextBenchmark::run();
}
