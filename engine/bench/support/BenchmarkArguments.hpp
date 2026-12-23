#pragma once

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace haylen::bench {

// The options of the command line of a benchmark, each a name that starts with `--` followed by its value.
class BenchmarkArguments final {
  public:
    // The largest count that a list of counts takes.
    static constexpr int kMaxCount = 100000;

    // Reads the options that the benchmark takes. Throws `std::invalid_argument` with a sentence that lists them for any other word and for an option without a value.
    BenchmarkArguments(int argc, char** argv, std::span<const std::string_view> options);

    // The value of the option, or nothing when the command line leaves it out.
    [[nodiscard]] std::optional<std::string_view> find(std::string_view option) const;

    // The counts of the option, whole numbers from 1 separated by commas, such as `1,2,4`, or `defaults` when the command line leaves it out. Throws `std::invalid_argument` for any other value.
    [[nodiscard]] std::vector<int> getCounts(std::string_view option, std::vector<int> defaults) const;

    // The one count of the option, or `standard` when the command line leaves it out. Throws `std::invalid_argument` for a list and for any other value.
    [[nodiscard]] int getCount(std::string_view option, int standard) const;

  private:
    [[nodiscard]] static int parseCount(std::string_view option, std::string_view text);

    std::map<std::string, std::string, std::less<>> values;
};

} // namespace haylen::bench
