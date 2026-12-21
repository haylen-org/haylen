#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace haylen::test {

// Damages the bytes of the `.navmesh2d` file of one small room, as the fuzzer of navigation meshes of 2D does, so a test replays an input that the fuzzer found.
class DamagedNavMeshes2D final {
  public:
    // The bytes of the room: a floor in four tiles with a pillar, a road and a link, built once.
    [[nodiscard]] static const std::vector<std::uint8_t>& getRoom();

    // An odd first byte keeps the rest of the input as a file. An even one flips the bits of the rest of the input into the room, from the offset its next two bytes name.
    [[nodiscard]] static std::vector<std::uint8_t> damage(std::span<const std::uint8_t> input);

    // Reads the bytes as a `.navmesh2d` file and asks the mesh that reads for a path, a ray, a move along its surface, random points and its triangles. The reader may refuse a file only as one that is damaged.
    static void read(std::span<const std::uint8_t> bytes);

  private:
    [[nodiscard]] static std::vector<std::uint8_t> build();
};

} // namespace haylen::test
