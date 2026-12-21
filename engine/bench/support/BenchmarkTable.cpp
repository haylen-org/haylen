#include "support/BenchmarkTable.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <format>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "support/Environment.hpp"

namespace haylen::bench {

void BenchmarkTable::printTitles(std::string_view subject, std::span<const std::string_view> columns) {
    std::string line = std::format("{:<{}} {:>{}} {:>{}} {:>{}} {:>{}} {:>8}", subject, kNameWidth, "Average ms", kTimeWidth, "P50 ms", kTimeWidth, "P95 ms", kTimeWidth, "P99 ms", kTimeWidth, "Runs");
    for (const std::string_view title : columns) {
        line += std::format(" {:>12}", title);
    }

    std::printf("%s\n", line.c_str());
}

void BenchmarkTable::measure(std::string_view name, int runs, const std::function<void()>& work) {
    work();
    measureCold(name, runs, work);
}

void BenchmarkTable::measureCold(std::string_view name, int runs, const std::function<void()>& work) {
    std::vector<double> milliseconds;
    milliseconds.reserve(static_cast<std::size_t>(runs));
    for (int run = 0; run < runs; ++run) {
        const auto start = std::chrono::steady_clock::now();
        work();
        milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }

    addRow(name, milliseconds);
}

void BenchmarkTable::addRow(std::string_view name, std::span<const double> milliseconds, std::span<const Column> columns) {
    std::vector<double> sorted(milliseconds.begin(), milliseconds.end());
    std::ranges::sort(sorted);
    const double average = sorted.empty() ? 0.0 : std::accumulate(sorted.begin(), sorted.end(), 0.0) / static_cast<double>(sorted.size());

    const double median = getPercentile(sorted, 0.5);
    const double high = getPercentile(sorted, 0.95);
    const double highest = getPercentile(sorted, 0.99);
    std::string line = std::format("{:<{}} {:>{}.4f} {:>{}.4f} {:>{}.4f} {:>{}.4f} {:>8}", name, kNameWidth, average, kTimeWidth, median, kTimeWidth, high, kTimeWidth, highest, kTimeWidth, sorted.size());
    for (const Column& column : columns) {
        line += std::format(" {:>12}", column.value);
    }

    std::printf("%s\n", line.c_str());
    writeResult(name, sorted, average, columns);
}

void BenchmarkTable::printValue(std::string_view name, std::string_view value) {
    std::printf("%s\n", std::format("{:<{}} {:>{}}", name, kNameWidth, value, kTimeWidth).c_str());
}

double BenchmarkTable::getPercentile(std::span<const double> sorted, double fraction) {
    if (sorted.empty()) {
        return 0.0;
    }

    const auto rank = static_cast<std::size_t>(std::ceil(fraction * static_cast<double>(sorted.size())));
    return sorted[std::clamp<std::size_t>(rank, 1, sorted.size()) - 1];
}

// Each row is one line of the file, so a benchmark that stops halfway leaves the rows it finished.
void BenchmarkTable::writeResult(std::string_view name, std::span<const double> sorted, double average, std::span<const Column> columns) {
    const std::string path = test::Environment::get(kResultsVariable.data());
    if (path.empty()) {
        return;
    }

    core::Json extra = core::Json::object();
    for (const Column& column : columns) {
        extra[std::string(column.title)] = column.value;
    }

    const core::Json row = {{"name", name}, {"runs", sorted.size()}, {"average", average}, {"p50", getPercentile(sorted, 0.5)}, {"p95", getPercentile(sorted, 0.95)}, {"p99", getPercentile(sorted, 0.99)}, {"columns", extra}};
    std::ofstream file(path, std::ios::app);
    if (!file) {
        throw std::runtime_error(std::format("The benchmark could not open the file of its results \"{}\".", path));
    }

    file << row.dump() << '\n';
}

} // namespace haylen::bench
