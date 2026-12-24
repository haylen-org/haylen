#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/PointNodes3D.hpp"
#include "3d/graphics/PointPlanner3D.hpp"
#include "3d/graphics/PointPool3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class PointCloudBody3D;
class PointCloudData3D;
class Shaders3D;

// What the point clouds of an engine draw with together. Once in each frame that something changed in, it picks the nodes that the views of every cloud need within the most points that the clouds may draw, brings the points of those that the pool lacks, from memory at once and from a file through the I/O pool, and tells each cloud the nodes that it draws. A node draws once its points and those of every node above it are here, so a cloud shows the coarser points until the finer ones arrive.
class PointCloudKit3D final {
  public:
    PointCloudKit3D(graphics::Device& graphicsDevice, core::JobSystem& jobSystem, const Shaders3D& shaderPackages, std::size_t mostPoints) noexcept;

    // Lets go of the device, the points and the loads under way, before they end. Clouds that a script still holds draw no more.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return device != nullptr;
    }

    // The most points that every cloud draws together.
    void setMaxPoints(std::size_t value) noexcept;
    [[nodiscard]] std::size_t getMaxPoints() const noexcept {
        return maxPoints;
    }

    // A number for a new cloud that no other one takes.
    [[nodiscard]] std::uint64_t makeId() noexcept {
        return ++lastId;
    }

    // The places of the nodes of the data, which the clouds that show it share.
    [[nodiscard]] std::shared_ptr<PointNodes3D> getNodes(const std::shared_ptr<const PointCloudData3D>& data);

    // Takes a view of a cloud in the frame.
    void see(std::shared_ptr<PointCloudBody3D> body, const PointPlanner3D::Sight& sight);

    // Picks the nodes of every cloud that a view saw since the last call. Each cloud asks for it before it draws, and only the first call after a view has work to do.
    void update();

    // Tells that a cloud changed what its nodes follow besides its views, such as its data or the gap between its points.
    void invalidate() noexcept {
        changed = true;
    }

    // Lets go of the points of the clouds that ended, and of those that the streamed memory of the device no longer has room for. The plugin calls it at the start of each frame.
    void beginFrame();

    // Goes on with the reads whose bytes arrived, lets go of those that nothing waits for anymore, and answers whether the next frame has something to do for it.
    [[nodiscard]] bool settle();

    // Whether a cloud that a view of the last frame saw still waits for its first points.
    [[nodiscard]] bool isWaiting() const noexcept {
        return waiting;
    }

    [[nodiscard]] graphics::Device& getDevice() const noexcept {
        return *device;
    }
    [[nodiscard]] const Shaders3D& getShaders() const noexcept {
        return *shaders;
    }
    [[nodiscard]] const PointPool3D& getPool() const noexcept {
        return pool;
    }

    // The quads of a node of so many points, which its cube scales and its instance fills.
    [[nodiscard]] const Mesh3D& getMesh(std::size_t points);

  private:
    // A view of a cloud, by the number of the cloud, which outlives it, and its place among the views of the frame, since several views may see one cloud.
    struct Seen {
        std::shared_ptr<PointCloudBody3D> body{};
        std::uint64_t id = 0;
        std::size_t place = 0;
        PointPlanner3D::Sight sight{};
    };

    // The points of a node on their way from its file, with the offset whose bytes they wait for and the last plan that picked the node.
    struct Reading {
        std::shared_ptr<PointNodes3D> nodes{};
        std::uint32_t node = 0;
        std::vector<std::uint8_t> bytes{};
        std::optional<std::uint64_t> waitingAt{};
        std::uint64_t picked = 0;
        bool arrived = false;
    };

    // The most reads at once, and the most nodes that a frame copies from memory into the pool.
    static constexpr std::size_t kMaxReads = 8;
    static constexpr std::size_t kMaxCopies = 64;

    // The share of the streamed memory of the device that the clouds take at most, as a divisor, and the room that the pool keeps past the most points, for blocks that nodes leave partly empty.
    static constexpr std::size_t kMemoryShare = 2;
    static constexpr double kPoolRoom = 1.5;

    // The sizes of nodes in blocks of the pool: 1, 2, 4 and 8.
    static constexpr std::size_t kSizes = 4;

    [[nodiscard]] std::size_t getMostTextures() const noexcept;

    // Whether the clouds and their views are those of the last plan.
    [[nodiscard]] bool isSameView() const noexcept;
    void gatherClouds();
    void makePicks();
    void placeNodes();
    void showNodes();

    // Lets go of the reads for nodes that the last plan left out, and answers whether there were any.
    bool dropReadings();

    // Copies or reads the points of a node that the pool lacks.
    void bring(const std::shared_ptr<PointNodes3D>& nodes, std::uint32_t node);
    [[nodiscard]] bool store(PointNodes3D& nodes, std::uint32_t node, std::span<const std::uint8_t> bytes);
    void read(const std::shared_ptr<Reading>& reading);
    static void fail(Reading& reading, const std::string& error);

    graphics::Device* device = nullptr;
    core::JobSystem* jobs = nullptr;
    const Shaders3D* shaders = nullptr;
    std::size_t maxPoints = 0;
    PointPool3D pool;
    PointPlanner3D planner;
    std::array<Mesh3D, kSizes> meshes;
    std::vector<std::shared_ptr<PointNodes3D>> held;
    std::vector<std::shared_ptr<Reading>> readings;

    // The views since the last plan, sorted by their clouds, and those of the plan before.
    std::vector<Seen> seen;
    std::vector<Seen> planned;

    // What a plan works on, whose room stays from one to the next: the clouds with their views, the picks, and for each pick whether it draws and the octants whose nodes draw.
    std::vector<std::shared_ptr<PointCloudBody3D>> bodies;
    std::vector<PointPlanner3D::Cloud> clouds;
    std::vector<PointPlanner3D::Sight> sights;
    std::vector<PointPlanner3D::Pick> picks;
    std::vector<std::uint8_t> drawn;
    std::vector<std::uint8_t> children;
    std::vector<std::uint8_t> scratch;
    std::uint64_t lastId = 0;
    std::uint64_t plan = 0;
    std::size_t copies = 0;
    bool changed = false;

    // Whether the last plan picked a node that found every read taken.
    bool lacking = false;

    // Whether a view saw a cloud since the frame began.
    bool looked = false;
    bool waiting = false;

    // The last member, so the reads under way let go before anything they reach.
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
