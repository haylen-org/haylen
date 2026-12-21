#include "haylen/ui/NodeKey.hpp"

#include "haylen/core/Fnv1a.hpp"

namespace haylen::ui {

NodeKey NodeKey::forId(std::string_view id) noexcept {
    core::Fnv1a<std::uint32_t> hash;
    mixName(hash, id);
    return NodeKey(hash.getValue());
}

NodeKey NodeKey::forPlace(NodeKey parent, std::string_view kind, std::size_t siblingIndex) noexcept {
    core::Fnv1a<std::uint32_t> hash(parent.value);
    mixName(hash, kind);
    hash.mix(static_cast<std::uint32_t>(siblingIndex));
    return NodeKey(hash.getValue());
}

void NodeKey::mixName(core::Fnv1a<std::uint32_t>& hash, std::string_view name) noexcept {
    hash.mix(name);

    // A separator ends the name, so a name and the number after it never hash as a longer name.
    hash.mix(kNameEnd);
}

} // namespace haylen::ui
