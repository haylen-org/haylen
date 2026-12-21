#pragma once

#include <functional>
#include <span>
#include <string>
#include <string_view>

namespace haylen::bench {

// The table that every benchmark prints its measurements in: one row for each measurement with the average, the median and the 95th and 99th percentiles of the milliseconds of one run, the number of runs and the columns that the benchmark adds, such as the time of the GPU. When the variable `HAYLEN_BENCHMARK_RESULTS` names a file, each row also joins that file as one line of JSON, from which `haylen engine bench` shows the same report for every machine and device.
class BenchmarkTable final {
  public:
    static constexpr std::string_view kResultsVariable = "HAYLEN_BENCHMARK_RESULTS";

    // A column that a benchmark adds to the times of its rows, with its title and the text of the value of one row.
    struct Column {
        std::string_view title;
        std::string value;
    };

    // Prints the titles of the table, with the title of the measurements and those of the columns that the benchmark adds.
    static void printTitles(std::string_view subject, std::span<const std::string_view> columns = {});

    // Runs the work once to warm it up and then times each run on its own.
    static void measure(std::string_view name, int runs, const std::function<void()>& work);

    // Times each run on its own without a run to warm it up, for work whose first run counts, such as a cache that starts empty.
    static void measureCold(std::string_view name, int runs, const std::function<void()>& work);

    // Prints the row of a measurement from the milliseconds of each of its runs and writes it into the file of the results.
    static void addRow(std::string_view name, std::span<const double> milliseconds, std::span<const Column> columns = {});

    // Prints a value that a benchmark reports next to its times, such as a count that shows the work was done.
    static void printValue(std::string_view name, std::string_view value);

    // The value under which the fraction of the sorted samples lies, by the nearest rank.
    [[nodiscard]] static double getPercentile(std::span<const double> sorted, double fraction);

  private:
    static constexpr int kNameWidth = 60;
    static constexpr int kTimeWidth = 10;

    static void writeResult(std::string_view name, std::span<const double> sorted, double average, std::span<const Column> columns);
};

} // namespace haylen::bench
