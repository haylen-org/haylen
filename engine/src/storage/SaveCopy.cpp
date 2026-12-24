#include "haylen/storage/SaveCopy.hpp"

#include <algorithm>
#include <format>
#include <limits>
#include <utility>

#include "haylen/core/Crypto.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Hex.hpp"
#include "haylen/core/JsonValidator.hpp"

namespace haylen::storage {

// The id comes from the random source of the system, since two writes with one id would make a save disappear without a word.
SaveCopy::SaveCopy(core::Json value, core::Json text, std::int64_t time, int appVersion, std::vector<std::string> known) : id(core::Hex::encode(core::Crypto::randomBytes(kIdBytes))), ancestors(std::move(known)), data(std::move(value)), summary(std::move(text)), savedAt(time), version(appVersion) {}

bool SaveCopy::isId(const core::Json& value) {
    if (!value.is_string()) {
        return false;
    }

    const auto& text = value.get_ref<const std::string&>();
    return text.size() == kIdBytes * 2 && std::ranges::all_of(text, [](char letter) { return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f'); });
}

// The checksum covers every other field, in the order of the keys, which JSON objects keep sorted.
std::string SaveCopy::checksumOf(const core::Json& saved) {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(saved.dump());
    return std::format("{:016x}", hash.getValue());
}

// The checksum only finds damage, since anyone can compute it again, so every field is checked to hold what a write stores, and the depth before anything walks the value.
std::optional<SaveCopy> SaveCopy::parse(std::string_view text) {
    if (core::JsonValidator::findTooDeep(text, kMaxDepth)) {
        return std::nullopt;
    }

    core::Json saved = core::Json::parse(text, nullptr, false);
    if (!saved.is_object()) {
        return std::nullopt;
    }

    const auto holds = [&saved](const char* key, auto check) { return saved.contains(key) && check(saved.at(key)); };
    const auto isInteger = [](const core::Json& value) { return value.is_number_integer(); };
    const auto isVersion = [](const core::Json& value) { return value.is_number_integer() && value.get<std::int64_t>() >= 1 && value.get<std::int64_t>() <= std::numeric_limits<int>::max(); };
    const auto isAncestry = [](const core::Json& value) { return value.is_array() && value.size() <= kMaxAncestors && std::ranges::all_of(value, &SaveCopy::isId); };
    const auto isObject = [](const core::Json& value) { return value.is_object(); };
    const auto isText = [](const core::Json& value) { return value.is_string(); };
    const bool whole = saved.contains("data") && holds("summary", isObject) && holds("savedAt", isInteger) && holds("version", isVersion) && holds("id", &SaveCopy::isId) && holds("ancestors", isAncestry) && holds("checksum", isText);
    if (!whole) {
        return std::nullopt;
    }

    const std::string checksum = saved.at("checksum").get<std::string>();
    saved.erase("checksum");
    if (checksum != checksumOf(saved)) {
        return std::nullopt;
    }

    SaveCopy copy;
    copy.id = saved.at("id").get<std::string>();
    copy.ancestors = saved.at("ancestors").get<std::vector<std::string>>();
    copy.data = std::move(saved.at("data"));
    copy.summary = std::move(saved.at("summary"));
    copy.savedAt = saved.at("savedAt").get<std::int64_t>();
    copy.version = saved.at("version").get<int>();
    return copy;
}

core::Json SaveCopy::toJson() const {
    return {{"id", id}, {"ancestors", ancestors}, {"version", version}, {"savedAt", savedAt}, {"summary", summary}, {"data", data}};
}

std::string SaveCopy::toText() const {
    core::Json saved = toJson();
    std::string checksum = checksumOf(saved);
    saved["checksum"] = std::move(checksum);
    return saved.dump();
}

bool SaveCopy::knows(std::string_view other) const noexcept {
    return std::ranges::find(ancestors, other) != ancestors.end();
}

SaveCopy::Origin SaveCopy::compare(const SaveCopy& other) const noexcept {
    if (id == other.id) {
        return Origin::Same;
    }

    if (knows(other.id)) {
        return Origin::Ahead;
    }

    return other.knows(id) ? Origin::Behind : Origin::Apart;
}

bool SaveCopy::markShared() {
    if (knows(id)) {
        return false;
    }

    ancestors.push_back(id);
    if (ancestors.size() > kMaxAncestors) {
        ancestors.erase(ancestors.begin());
    }

    return true;
}

// The two lists give their newest ids in turn, so the older ones of both leave first, and the ids of the two copies themselves always stay.
SaveCopy SaveCopy::settle(SaveCopy content, const SaveCopy& first, const SaveCopy& second) {
    std::vector<std::string> newest;
    // clang-format off
    const auto keep = [&newest](const std::string& value) {
        if (newest.size() < kMaxAncestors && std::ranges::find(newest, value) == newest.end()) {
            newest.push_back(value);
        }
    };
    // clang-format on
    keep(first.id);
    keep(second.id);
    for (std::size_t back = 0; back < std::max(first.ancestors.size(), second.ancestors.size()); ++back) {
        if (back < first.ancestors.size()) {
            keep(first.ancestors[first.ancestors.size() - 1 - back]);
        }

        if (back < second.ancestors.size()) {
            keep(second.ancestors[second.ancestors.size() - 1 - back]);
        }
    }

    std::ranges::reverse(newest);
    return SaveCopy(std::move(content.data), std::move(content.summary), content.savedAt, content.version, std::move(newest));
}

} // namespace haylen::storage
