#include "haylen/ui/NodeKey.hpp"

namespace haylen::ui {

NodeKey NodeKey::forId(std::string_view id) noexcept {
    return NodeKey(mix(kOffsetBasis, id));
}

NodeKey NodeKey::forPlace(NodeKey parent, std::string_view kind, std::size_t siblingIndex) noexcept {
    const std::uint32_t hash = mix(mix(parent.value, kind), static_cast<std::uint32_t>(siblingIndex));
    return NodeKey(hash);
}

// The hash of FNV-1a, which spreads ids and places well and costs a multiplication for each byte.
std::uint32_t NodeKey::mix(std::uint32_t hash, std::string_view bytes) noexcept {
    for (const char byte : bytes) {
        hash = (hash ^ static_cast<unsigned char>(byte)) * kPrime;
    }

    // A separator ends the name, so the kind "ab" at a place differs from the kind "a" at a place whose bytes start with "b".
    return (hash ^ 0xFFU) * kPrime;
}

std::uint32_t NodeKey::mix(std::uint32_t hash, std::uint32_t number) noexcept {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        hash = (hash ^ ((number >> shift) & 0xFFU)) * kPrime;
    }

    return hash;
}

} // namespace haylen::ui
