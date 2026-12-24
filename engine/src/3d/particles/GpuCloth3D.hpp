#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <vector>

#include "3d/particles/ClothSettings3D.hpp"
#include "3d/particles/ClothShape3D.hpp"
#include "3d/particles/ClothSolver3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/ComputePrograms.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles3d {

class GpuSimulation3D;

// The points of a cloth on the GPU, which the compute programs of the package `cloth3d` move and write into the vertices of its mesh as `ClothSolver3D` does on the CPU.
class GpuCloth3D final {
  public:
    // The programs of the package, in its order.
    enum class Program : std::uint8_t {
        Start,
        Key,
        Near,
        Predict,
        Solve,
        Separate,
        Settle,
        Face,
        Show,
        ShowMotion,
    };

    // Reads the shape once. The mesh holds a vertex for each one of the shape, which compute programs write. A cloth that keeps a distance from itself needs buffers to find its near points in.
    GpuCloth3D(GpuSimulation3D& simulation, const ClothShape3D& shape, const graphics3d::Mesh3D& mesh, bool selfCollision);

    GpuCloth3D(const GpuCloth3D&) = delete;
    GpuCloth3D& operator=(const GpuCloth3D&) = delete;

    // Whether the programs compiled. An answer of `false` marks the frame as incomplete.
    [[nodiscard]] bool isReady();

    // The simulation as `ClothSolver3D` describes it.
    void restart(const ClothSettings3D& settings);
    void findNear(const ClothSettings3D& settings);
    void step(const ClothSettings3D& settings);
    void updateNormals(const ClothSettings3D& settings);
    void show(const ClothSettings3D& settings, float lead, graphics3d::Mesh3D& mesh);

  private:
    // The uniform block `cloth3d_step`.
    struct Step {
        std::array<std::int32_t, 4> counts{};
        std::array<std::int32_t, 4> layout{};
        math::Vec4 position{};
        math::Vec4 rotation{};
        math::Vec4 gravity{};
        math::Vec4 wind{};
        math::Vec4 gustSide{};
        math::Vec4 gustUp{};
        math::Vec4 gustAlong{};
        math::Vec4 shares{};
        math::Vec4 self{};
        math::Vec4 low{};
        math::Vec4 high{};
        math::Vec4 solidPlace{};
        std::array<math::Vec4, Cloth3D::kMaxObstacles> obstacles{};
        std::array<math::Vec4, Cloth3D::kMaxObstacles> obstacleWays{};
        std::array<math::Vec4, Cloth3D::kMaxObstacles> obstacleSpeeds{};
    };

    static constexpr int kGroup = 128;

    // The floats of a place and those of the state of a point: where it stood, its speed and its normal.
    static constexpr std::size_t kPlaceFloats = 4;
    static constexpr std::size_t kStateFloats = 12;

    // The words of the points near a point: their count and the most of them.
    static constexpr std::size_t kNearWords = ClothSolver3D::kMaxNear + 1;

    // The kind of a link stands in the bits above the number of its other point.
    static constexpr unsigned kHoldShift = 30;

    [[nodiscard]] static std::array<std::int32_t, 4> describeLayout(const graphics3d::Mesh3D& mesh);
    [[nodiscard]] static math::Vec4 join(math::Vec3 value, float last) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> packLinks(const ClothShape3D::Lists<ClothShape3D::Link>& links);
    [[nodiscard]] static std::vector<std::uint32_t> packCorners(const ClothShape3D::Lists<ClothShape3D::Corner>& corners);
    [[nodiscard]] static std::vector<std::uint32_t> packVertices(std::span<const ClothShape3D::Vertex> vertices);

    // A buffer that the programs only read, which comes back by itself with a new device, and one that they write.
    template <typename Item> [[nodiscard]] graphics::Buffer keep(const std::vector<Item>& items, std::string_view label);
    [[nodiscard]] graphics::Buffer make(std::size_t words, std::string_view label);
    [[nodiscard]] graphics::ComputePrograms::Named writeStep(const ClothSettings3D& settings, float lead);
    void dispatch(Program program, std::initializer_list<graphics::ComputePrograms::Named> named, std::size_t invocations);
    [[nodiscard]] graphics::ComputePrograms::Named getRests() const;
    [[nodiscard]] graphics::ComputePrograms::Named getPlaces() const;
    [[nodiscard]] graphics::ComputePrograms::Named getStates() const;
    [[nodiscard]] graphics::ComputePrograms::Named getMoved() const;
    [[nodiscard]] graphics::ComputePrograms::Named getNear() const;

    GpuSimulation3D& gpu;
    graphics::ComputePrograms& programs;
    std::size_t pointCount = 0;
    std::size_t vertexCount = 0;
    std::array<std::int32_t, 4> layout{};
    graphics::Buffer rests;
    graphics::Buffer links;
    graphics::Buffer corners;
    graphics::Buffer vertices;

    // The points before and after a pass over their links, which change places.
    graphics::Buffer places;
    graphics::Buffer moved;
    graphics::Buffer states;

    // The bucket of each point, the points in the order of their buckets, where those of each bucket start, and the points near each point, without buckets for a cloth that passes through itself.
    std::size_t bucketCount = 0;
    graphics::Buffer keys;
    graphics::Buffer order;
    graphics::Buffer starts;
    graphics::Buffer neighbors;
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::GpuCloth3D::Program> : EnumTable<haylen::particles3d::GpuCloth3D::Program> {
    static constexpr std::array<Entry, 10> kNames{{{"start", Value::Start}, {"key", Value::Key}, {"near", Value::Near}, {"predict", Value::Predict}, {"solve", Value::Solve}, {"separate", Value::Separate}, {"settle", Value::Settle}, {"face", Value::Face}, {"show", Value::Show}, {"showMotion", Value::ShowMotion}}};
};

} // namespace haylen::core
