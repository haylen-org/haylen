#include "support/DamagedNavMeshes2D.hpp"

#include <stdexcept>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/math/Random.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::test {

std::vector<std::uint8_t> DamagedNavMeshes2D::build() {
    navigation2d::SourceGeometry2D source;
    source.addBox({0.0F, 0.0F}, {100.0F, 100.0F});
    source.addBox({0.0F, 70.0F}, {100.0F, 10.0F}, {.area = "road"});
    source.addCircle({{-30.0F, -30.0F}, 12.0F}, navigation2d::SourceGeometry2D::kNone);
    source.addLink({.from = {-90.0F, -90.0F}, .to = {90.0F, -90.0F}});

    navigation2d::NavMeshSettings2D settings;
    settings.tileSize = 100.0F;
    return navigation2d::NavMesh2D::build(NavMeshBackends2D::getDelaunay(), source, settings).encode();
}

const std::vector<std::uint8_t>& DamagedNavMeshes2D::getRoom() {
    static const std::vector<std::uint8_t>& room = *new std::vector<std::uint8_t>(build());
    return room;
}

std::vector<std::uint8_t> DamagedNavMeshes2D::damage(std::span<const std::uint8_t> input) {
    if (input.size() < 3 || (input[0] & 1U) != 0) {
        return input.empty() ? std::vector<std::uint8_t>{} : std::vector<std::uint8_t>(input.begin() + 1, input.end());
    }

    std::vector<std::uint8_t> room = getRoom();
    const std::size_t offset = (static_cast<std::size_t>(input[1]) | (static_cast<std::size_t>(input[2]) << 8U)) % room.size();
    for (std::size_t index = 3; index < input.size(); ++index) {
        room[(offset + index - 3) % room.size()] ^= input[index];
    }

    return room;
}

void DamagedNavMeshes2D::read(std::span<const std::uint8_t> bytes) {
    try {
        const navigation2d::NavMesh2D mesh = navigation2d::NavMesh2D::decode(NavMeshBackends2D::getDelaunay(), bytes, "fuzz.navmesh2d");
        math::Random random(1);
        static_cast<void>(mesh.findPath({-80.0F, 40.0F}, {80.0F, -40.0F}, {.radius = 4.0F}));
        static_cast<void>(mesh.raycast({-80.0F, 40.0F}, {80.0F, -40.0F}));
        static_cast<void>(mesh.moveAlongSurface({-80.0F, 40.0F}, {80.0F, -40.0F}));
        static_cast<void>(mesh.findRandomPoint(random));
        static_cast<void>(mesh.findRandomPointAround({0.0F, 0.0F}, 30.0F, random));
        static_cast<void>(mesh.getTriangles());
    } catch (const std::runtime_error&) {}
}

} // namespace haylen::test
