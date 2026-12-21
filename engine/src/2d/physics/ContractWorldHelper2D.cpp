#include "2d/physics/ContractWorldHelper2D.hpp"

#include "2d/physics/ContractTypes2D.hpp"

namespace haylen::physics2d {

void ContractWorldHelper2D::saveState(std::vector<std::byte>& bytes) const {
    client.saveState(ContractTypes2D::appendBytesTo(bytes));
}

bool ContractWorldHelper2D::restoreState(std::span<const std::byte>& bytes) {
    return ContractTypes2D::restoreFrom(client, bytes);
}

void ContractWorldHelper2D::hashLayout(core::Fnv1a<std::uint64_t>& hash) const {
    hash = core::Fnv1a<std::uint64_t>(client.hashLayout(hash.getValue()));
}

void ContractWorldHelper2D::hashState(core::Fnv1a<std::uint64_t>& hash) const {
    hash = core::Fnv1a<std::uint64_t>(client.hashState(hash.getValue()));
}

} // namespace haylen::physics2d
