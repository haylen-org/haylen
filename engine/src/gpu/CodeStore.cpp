#include "gpu/CodeStore.hpp"

#include <cstring>
#include <utility>

namespace haylen::gpu {

CodeStore::CodeStore(std::span<const std::byte> bytes) : entries(read(bytes)) {}

template <typename Value> Value CodeStore::readNumber(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    Value value = 0;
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

template <typename Value> void CodeStore::writeNumber(std::vector<std::byte>& bytes, Value value) {
    const std::span<const std::byte> written = std::as_bytes(std::span(&value, 1));
    bytes.insert(bytes.end(), written.begin(), written.end());
}

// The file stays on the machine that wrote it, so its numbers keep the byte order of the processor. Every size is checked against the bytes that are left, and a store that ends early or goes on past its last entry gives none of its code.
CodeStore::Entries CodeStore::read(std::span<const std::byte> bytes) {
    if (bytes.size() < kHeaderSize || readNumber<std::uint32_t>(bytes, 0) != kSignature) {
        return {};
    }

    Entries found;
    const auto count = readNumber<std::uint32_t>(bytes, 4);
    std::span<const std::byte> left = bytes.subspan(kHeaderSize);
    for (std::uint32_t index = 0; index < count; ++index) {
        if (left.size() < kEntrySize) {
            return {};
        }

        const PipelineKey key({.first = readNumber<std::uint64_t>(left, 0), .second = readNumber<std::uint64_t>(left, 8)});
        const auto format = readNumber<std::uint32_t>(left, 16);
        const auto size = readNumber<std::uint32_t>(left, 20);
        left = left.subspan(kEntrySize);
        if (size == 0 || size > left.size()) {
            return {};
        }

        const std::span<const std::byte> code = left.first(size);
        found.insert_or_assign(key, Entry{.code = {.format = format, .bytes = {code.begin(), code.end()}}});
        left = left.subspan(size);
    }

    return left.empty() ? std::move(found) : Entries{};
}

std::optional<CodeStore::Code> CodeStore::find(const PipelineKey& key) {
    const std::scoped_lock lock(mutex);
    const auto found = entries.find(key);
    if (found == entries.end()) {
        return std::nullopt;
    }

    found->second.used = true;
    return found->second.code;
}

void CodeStore::add(const PipelineKey& key, Code code) {
    if (code.bytes.empty()) {
        return;
    }

    const std::scoped_lock lock(mutex);
    entries.insert_or_assign(key, Entry{.code = std::move(code), .used = true});
}

void CodeStore::remove(const PipelineKey& key) {
    const std::scoped_lock lock(mutex);
    entries.erase(key);
}

std::vector<std::byte> CodeStore::toBytes(std::size_t limit) const {
    const std::scoped_lock lock(mutex);
    std::size_t size = kHeaderSize;
    for (const auto& [key, entry] : entries) {
        size += kEntrySize + entry.code.bytes.size();
    }

    const bool outgrown = size > limit;
    std::vector<std::byte> bytes;
    bytes.reserve(outgrown ? limit : size);
    writeNumber(bytes, kSignature);
    writeNumber(bytes, std::uint32_t{0});
    std::uint32_t count = 0;
    for (const auto& [key, entry] : entries) {
        if (outgrown && !entry.used) {
            continue;
        }

        const PipelineKey::Words words = key.getWords();
        writeNumber(bytes, words.first);
        writeNumber(bytes, words.second);
        writeNumber(bytes, entry.code.format);
        writeNumber(bytes, static_cast<std::uint32_t>(entry.code.bytes.size()));
        bytes.insert(bytes.end(), entry.code.bytes.begin(), entry.code.bytes.end());
        ++count;
    }

    if (count == 0) {
        return {};
    }

    std::memcpy(bytes.data() + 4, &count, sizeof(count));
    return bytes;
}

} // namespace haylen::gpu
