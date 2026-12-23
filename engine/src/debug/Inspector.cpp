#include "haylen/debug/Inspector.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <system_error>

#include <fast_float/fast_float.h>

#include "haylen/core/Utf8.hpp"

namespace haylen::debug {

Inspector::Writer::~Writer() {
    listing.entries.erase(std::next(listing.entries.begin(), static_cast<std::ptrdiff_t>(count)), listing.entries.end());
}

Inspector::Entry& Inspector::Writer::add(std::string_view key, std::string_view type, bool expandable) {
    if (isFull()) {
        throw std::length_error("A listing of the inspector holds no more entries.");
    }

    if (count == listing.entries.size()) {
        listing.entries.emplace_back();
    }

    Entry& entry = listing.entries[count];
    ++count;
    entry.key.assign(key);
    entry.type.assign(type);
    entry.value.clear();
    entry.editable = false;
    entry.expandable = expandable;
    entry.metadata.clear();
    return entry;
}

void Inspector::Metadata::clear() noexcept {
    group.clear();
    hint.clear();
    range.reset();
    unit.clear();
    options.clear();
}

core::Json Inspector::describeEntry(const Entry& entry) {
    core::Json described{{"key", entry.key}, {"type", entry.type}, {"value", entry.value}, {"editable", entry.editable}, {"expandable", entry.expandable}};
    const Metadata& metadata = entry.metadata;
    if (!metadata.group.empty()) {
        described["group"] = metadata.group;
    }

    if (!metadata.hint.empty()) {
        described["hint"] = metadata.hint;
    }

    if (metadata.range) {
        described["min"] = metadata.range->min;
        described["max"] = metadata.range->max;
        described["step"] = metadata.range->step;
    }

    if (!metadata.unit.empty()) {
        described["unit"] = metadata.unit;
    }

    if (!metadata.options.empty()) {
        described["options"] = metadata.options;
    }

    return described;
}

std::vector<std::string> Inspector::splitPath(std::string_view path) {
    std::vector<std::string> keys;
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find('.', start), path.size());
        if (end > start) {
            keys.emplace_back(path.substr(start, end - start));
        }

        start = end + 1;
    }

    return keys;
}

std::string Inspector::joinPath(std::span<const std::string> path) {
    std::string joined;
    for (const std::string& key : path) {
        appendKey(joined, key);
    }

    return joined;
}

void Inspector::appendKey(std::string& path, std::string_view key) {
    if (!path.empty()) {
        path += '.';
    }

    path += key;
}

void Inspector::appendText(std::string& output, std::string_view text, std::size_t limit) {
    const std::size_t start = output.size();
    std::size_t offset = 0;
    while (offset < text.size()) {
        const std::size_t before = output.size();
        core::Utf8::append(output, core::Utf8::decode(text, offset));
        if (output.size() - start > limit) {
            output.resize(before);
            break;
        }
    }
}

// The digits go through a buffer on the stack, since the standard formatting of a floating point number may allocate, and the inspector lists the same values again four times per second.
void Inspector::appendNumber(std::string& output, double value) {
    std::array<char, 32> buffer{};
    char* const last = buffer.data() + buffer.size();
    const bool fits = std::abs(value) <= static_cast<double>(std::numeric_limits<float>::max());
    const float single = fits ? static_cast<float>(value) : 0.0F;
    const std::to_chars_result written = static_cast<double>(single) == value ? std::to_chars(buffer.data(), last, single) : std::to_chars(buffer.data(), last, value);
    output.append(buffer.data(), written.ptr);
}

void Inspector::appendInteger(std::string& output, std::int64_t value) {
    std::array<char, 24> buffer{};
    const std::to_chars_result written = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    output.append(buffer.data(), written.ptr);
}

void Inspector::appendTuple(std::string& output, std::span<const float> values) {
    appendEach(output, values);
}

void Inspector::appendTuple(std::string& output, std::span<const double> values) {
    appendEach(output, values);
}

template <typename Number> void Inspector::appendEach(std::string& output, std::span<const Number> values) {
    output += '(';
    for (std::size_t index = 0; index < values.size(); ++index) {
        if (index > 0) {
            output += ", ";
        }

        appendNumber(output, values[index]);
    }

    output += ')';
}

void Inspector::appendCount(std::string& output, std::size_t count, std::string_view one, std::string_view many) {
    appendInteger(output, static_cast<std::int64_t>(count));
    output += ' ';
    output += count == 1 ? one : many;
}

bool Inspector::readNumbers(std::string_view text, std::span<float> values) noexcept {
    return readEach(text, values);
}

bool Inspector::readNumbers(std::string_view text, std::span<double> values) noexcept {
    return readEach(text, values);
}

template <typename Number> bool Inspector::readEach(std::string_view text, std::span<Number> values) noexcept {
    // clang-format off
    const auto trim = [](std::string_view part) {
        part.remove_prefix(std::min(part.find_first_not_of(' '), part.size()));
        part.remove_suffix(part.size() - (part.find_last_not_of(' ') + 1));
        return part;
    };
    // clang-format on

    std::string_view rest = trim(text);
    if (rest.starts_with('(') && rest.ends_with(')') && rest.size() > 1) {
        rest = rest.substr(1, rest.size() - 2);
    }

    for (std::size_t index = 0; index < values.size(); ++index) {
        const std::size_t comma = rest.find(',');
        const bool last = index + 1 == values.size();
        if (last != (comma == std::string_view::npos)) {
            return false;
        }

        const std::string_view number = trim(rest.substr(0, comma));
        const char* const end = number.data() + number.size();
        const auto [stop, error] = fast_float::from_chars(number.data(), end, values[index]);
        if (error != std::errc{} || stop != end || !std::isfinite(values[index])) {
            return false;
        }

        rest.remove_prefix(last ? rest.size() : comma + 1);
    }

    return true;
}

std::optional<std::uint32_t> Inspector::readIndex(std::string_view key) noexcept {
    std::uint32_t number = 0;
    const char* const last = key.data() + key.size();
    const auto [end, error] = std::from_chars(key.data(), last, number);
    return error == std::errc{} && end == last ? std::optional(number) : std::nullopt;
}

} // namespace haylen::debug
