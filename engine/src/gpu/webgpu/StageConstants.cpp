#include "gpu/webgpu/StageConstants.hpp"

#include <charconv>
#include <system_error>

#include "gpu/webgpu/Conversions.hpp"

namespace haylen::gpu::webgpu {

std::uint64_t StageConstants::findOverrides(std::string_view code) noexcept {
    std::uint64_t overrides = 0;
    for (std::size_t found = code.find(kIdAttribute); found != std::string_view::npos; found = code.find(kIdAttribute, found + kIdAttribute.size())) {
        const char* const first = code.data() + found + kIdAttribute.size();
        const char* const last = code.data() + code.size();
        std::size_t id = 0;
        const std::from_chars_result read = std::from_chars(first, last, id);
        if (read.ec != std::errc() || read.ptr == last || *read.ptr != ')' || id >= kMaxConstants) {
            continue;
        }

        const std::string_view rest = code.substr(static_cast<std::size_t>(read.ptr + 1 - code.data()));
        const std::size_t word = rest.find_first_not_of(" \t\r\n");
        if (word != std::string_view::npos && rest.substr(word).starts_with(kOverride)) {
            overrides |= std::uint64_t{1} << id;
        }
    }

    return overrides;
}

void StageConstants::set(std::uint64_t constants) noexcept {
    count = 0;
    for (std::size_t id = 0; id < kMaxConstants; ++id) {
        if (((constants >> id) & 1U) == 0) {
            continue;
        }

        std::array<char, 2>& key = keys[count];
        const std::to_chars_result written = std::to_chars(key.data(), key.data() + key.size(), id);
        WGPUConstantEntry& entry = entries[count];
        entry = WGPU_CONSTANT_ENTRY_INIT;
        entry.key = Conversions::toText({key.data(), static_cast<std::size_t>(written.ptr - key.data())});
        entry.value = 1.0;
        ++count;
    }
}

} // namespace haylen::gpu::webgpu
