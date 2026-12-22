#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>

#include "haylen/text/Buffer.hpp"
#include "haylen/text/HighlightRules.hpp"
#include "haylen/text/RuleHighlighter.hpp"

// The entry point libFuzzer calls with each input it generates, which must either read as highlight rules that then highlight the input itself, through an edit too, or fail with the error of a file that is not valid rules.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::string_view input(reinterpret_cast<const char*>(data), size);
    try {
        auto rules = std::make_shared<haylen::text::HighlightRules>(haylen::text::HighlightRules::parse(input, "fuzz.json"));
        haylen::text::Buffer buffer{haylen::text::Document(input)};
        haylen::text::RuleHighlighter highlighter(std::move(rules), buffer);
        static_cast<void>(highlighter.update(std::chrono::seconds(1)));
        buffer.replace(0, 0, "\n/*[[\"");
        static_cast<void>(highlighter.update(std::chrono::seconds(1)));
    } catch (const std::invalid_argument&) {}
    return 0;
}
