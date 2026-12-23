#include "support/BenchmarkArguments.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <stdexcept>
#include <system_error>

namespace haylen::bench {

BenchmarkArguments::BenchmarkArguments(int argc, char** argv, std::span<const std::string_view> options) {
    std::string names;
    for (const std::string_view option : options) {
        names += std::format("{}\"{}\"", names.empty() ? "" : ", ", option);
    }

    for (int index = 1; index < argc; index += 2) {
        const std::string_view name = argv[index];
        if (std::ranges::find(options, name) == options.end()) {
            throw std::invalid_argument(std::format("The benchmark does not take \"{}\". Its options are {}.", name, names));
        }
        if (index + 1 == argc) {
            throw std::invalid_argument(std::format("The option \"{}\" of the benchmark needs a value after it.", name));
        }

        values.insert_or_assign(std::string(name), argv[index + 1]);
    }
}

std::optional<std::string_view> BenchmarkArguments::find(std::string_view option) const {
    const auto found = values.find(option);
    return found == values.end() ? std::nullopt : std::optional<std::string_view>(found->second);
}

std::vector<int> BenchmarkArguments::getCounts(std::string_view option, std::vector<int> defaults) const {
    const std::optional<std::string_view> value = find(option);
    if (!value) {
        return defaults;
    }

    std::vector<int> counts;
    std::string_view rest = *value;
    for (std::size_t comma = rest.find(','); comma != std::string_view::npos; comma = rest.find(',')) {
        counts.push_back(parseCount(option, rest.substr(0, comma)));
        rest.remove_prefix(comma + 1);
    }

    counts.push_back(parseCount(option, rest));
    return counts;
}

int BenchmarkArguments::getCount(std::string_view option, int standard) const {
    const std::optional<std::string_view> value = find(option);
    return value ? parseCount(option, *value) : standard;
}

int BenchmarkArguments::parseCount(std::string_view option, std::string_view text) {
    int count = 0;
    const char* end = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), end, count);
    if (result.ec != std::errc() || result.ptr != end || count < 1 || count > kMaxCount) {
        throw std::invalid_argument(std::format("The option \"{}\" needs whole numbers from 1 to {}, not \"{}\".", option, kMaxCount, text));
    }

    return count;
}

} // namespace haylen::bench
