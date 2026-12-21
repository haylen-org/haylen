#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/2d/physics/WorldHelper2DClient.hpp"
#include "haylen/core/Fnv1a.hpp"

namespace haylen::physics2d {

// A helper of a world that a plugin adds through `haylen.physics2d.Worlds2D`, whose state joins the saved states, the layout and the state hash of the world through `haylen.physics2d.WorldHelper2D`.
class ContractWorldHelper2D final : public WorldHelper2D {
  public:
    explicit ContractWorldHelper2D(WorldHelper2DClient helper) noexcept : client(helper) {}

    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    WorldHelper2DClient client;
};

} // namespace haylen::physics2d
