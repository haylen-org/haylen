#include "haylen/debug/Inspector.hpp"

#include <algorithm>

#include "haylen/core/Utf8.hpp"

namespace haylen::debug {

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

} // namespace haylen::debug
