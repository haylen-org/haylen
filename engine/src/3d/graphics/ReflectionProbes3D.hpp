#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/ProbeFace3D.hpp"
#include "3d/graphics/ProbeTiles3D.hpp"
#include "3d/graphics/SkyBodies3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The light of the reflection probes that the views of the renderer see. One probe captures at a time: its faces draw as views of the world over as many frames as it asks for, the baker of the environments blurs them for each roughness in the frame after the last one, and the result folds over an octahedron into the place of the probe in a page of the layers of the light, where its last capture shows until then. A probe with an environment of its own takes the bake of that environment instead. A probe keeps its place while its world holds it, and gives it up once other probes need the room while no view sees it.
class ReflectionProbes3D final {
  public:
    // Where a view reads the light of a probe: the layer, the corner of the first level in texels, its side and the count of the levels, with a revision that grows with everything that lands there.
    struct Light {
        int layer = 0;
        int x = 0;
        int y = 0;
        int side = 0;
        int levels = 0;
        std::uint32_t revision = 0;
    };

    ReflectionProbes3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, EnvironmentBaker3D& baker, LightLayers3D& lightLayers, ProbeTiles3D& places) noexcept;

    // Starts a frame, which lets go of the probes that left their worlds and of the images of captures that none used for a while.
    void beginFrame(std::uint64_t value);

    // The faces that the frame draws of the capture that runs, or of the next one of the probes that the frame before saw: those without light first, and then the one whose last capture is the oldest. A probe that leaves its faces to the quality draws the given count, and a whole capture draws every face that is left in the frame, whatever its probe asks for.
    [[nodiscard]] std::vector<ProbeFace3D> takeFaces(bool whole, int facesPerFrame);

    // Hears how a face that the frame drew ended, which draws again when it waited for a pipeline.
    void finishFace(std::size_t index, bool waited) noexcept;

    // Ends the capture that runs with the sentence that says why its probe cannot draw, which the log keeps, and leaves the probe without light until its options change.
    void fail(std::string_view reason);

    // Hands a capture whose faces drew in the frames before to the baker, before the views of the frame ask for their light.
    void prepare();

    // The light of a probe for a view of the frame, or nothing while it has none.
    [[nodiscard]] std::optional<Light> request(const std::shared_ptr<RenderWorld3D>& world, const RenderWorld3D::ReflectionProbe& reflection);

    // Draws what the frame baked into the places of its probes, after the baker ran.
    void render();

    // Whether a probe that a view of the frame sees has no light yet.
    [[nodiscard]] bool isWaiting() const noexcept;

    // The probes that views of the frame see at a smaller resolution than they ask for, since the pages are full or smaller than their blocks.
    [[nodiscard]] std::size_t countReduced() const noexcept;

    // Moves the clock of the intervals, in the frames that draw nothing too.
    void advance(double seconds) noexcept {
        clock += seconds;
    }

    // Whether a capture runs or a probe that the last drawn frame saw has one to draw.
    [[nodiscard]] bool isCapturing() const noexcept;

    // Whether the frame drew faces of a probe that leaves their count to the quality.
    [[nodiscard]] bool isFollowingQuality() const noexcept {
        return followsQuality;
    }

    // Captures every probe again, since its light went with its GPU device.
    void forget() noexcept;

  private:
    static constexpr std::size_t kFaces = ProbeFace3D::kFaces;

    // The sky over a capture: the environment of the world with the last light of it that settled, its turn, and the sun and the moon. The light of a sky that is on its way to another one counts once it arrived, since only the end of that way shows the whole of it.
    struct Sky {
        std::uint32_t id = 0;
        std::uint32_t version = 0;
        std::uint32_t revision = 0;
        math::Quat turn = math::Quat::identity();
        SkyBodies3D bodies{};

        [[nodiscard]] bool isNear(const Sky& other) const noexcept {
            return id == other.id && version == other.version && revision == other.revision && turn == other.turn && bodies.isNear(other.bodies);
        }
    };

    // What a capture shows: its place in the world, the sky over it, the options that change it and the refreshes that the app asked for so far.
    struct Subject {
        math::DVec3 place{};
        Sky sky{};
        int resolution = 0;
        std::uint32_t layers = 0;
        float nearPlane = 0.0F;
        float farPlane = 0.0F;
        math::Color clearColor{};
        std::uint64_t refreshes = 0;

        // Whether another subject differs in anything but its place and its sky.
        [[nodiscard]] bool isSameBut(const Subject& other) const noexcept {
            return resolution == other.resolution && layers == other.layers && nearPlane == other.nearPlane && farPlane == other.farPlane && clearColor == other.clearColor && refreshes == other.refreshes;
        }
    };

    // The environment of a probe that captures nothing, as its light holds it, with the turn of the box that it follows.
    struct Source {
        std::uint32_t id = 0;
        std::uint32_t version = 0;
        std::uint32_t revision = 0;
        bool complete = false;
        math::Quat turn = math::Quat::identity();

        friend bool operator==(const Source&, const Source&) = default;
    };

    // A probe that a view saw: its world, its turn there and its options as the last view saw them, the frame of that view, what it shows now and what its light holds, the time its last capture started, and its place, which holds light once a capture or an environment landed there. A probe that failed waits for other options, and one that found no room in the pages also for a block that leaves them.
    struct Entry {
        std::weak_ptr<RenderWorld3D> world{};
        const RenderWorld3D* address = nullptr;
        std::uint64_t turn = 0;
        lighting3d::ReflectionProbe3D probe{};
        std::uint64_t seenFrame = 0;
        Subject subject{};
        std::optional<Subject> captured{};
        std::optional<Source> source{};
        double startedAt = 0.0;
        std::optional<ProbeTiles3D::Tile> tile{};
        bool ready = false;
        bool failed = false;
        std::optional<std::uint64_t> refusedAt{};
        std::uint32_t revision = 0;

        // Whether the sky over the probe waits for its programs in this frame, without which a capture would show the world of before.
        bool awaitsSky = false;
    };

    // The images of the captures of one resolution, and the environment that bakes them.
    struct Studio {
        int resolution = 0;
        std::array<graphics::RenderTarget, kFaces> faces{};
        std::optional<lighting3d::Environment3D> environment{};
        std::uint64_t usedFrame = 0;
    };

    // The capture that runs: the probe by its world and its turn, what it captures, when it started and the faces that drew.
    struct Job {
        const RenderWorld3D* address = nullptr;
        std::uint64_t turn = 0;
        Subject subject{};
        double startedAt = 0.0;
        std::array<bool, kFaces> drawn{};
    };

    // A cube that the frame folds into a place, turned by a rotation and scaled by an intensity.
    struct Fold {
        ProbeTiles3D::Tile tile{};
        gpu::Device::Image cube{};
        int cubeLevels = 0;
        int cubeSide = 0;
        math::Quat rotation = math::Quat::identity();
        float intensity = 1.0F;
    };

    struct LevelBlock {
        std::array<float, 4> place{};
        std::array<float, 4> turn{};
        std::array<float, 4> light{};
    };

    static constexpr std::string_view kProgram = "probe3d_level";
    static constexpr std::uint64_t kKeptFrames = 120;
    static constexpr int kSmallestSide = 2 * lighting3d::ReflectionProbe3D::kMinResolution;

    [[nodiscard]] Entry* find(const RenderWorld3D* world, std::uint64_t turn) noexcept;
    [[nodiscard]] static Subject getSubject(const RenderWorld3D& world, const RenderWorld3D::ReflectionProbe& reflection) noexcept;

    // The sky of a world over a place, with the light that the probe saw before while the new one is on its way.
    [[nodiscard]] Sky findSky(const RenderWorld3D& world, math::Vec3 place, const Sky& seen);

    // Whether the probe has something new to capture.
    [[nodiscard]] bool isDue(const Entry& entry) const noexcept;

    // Whether the last drawn frame saw a probe.
    [[nodiscard]] bool isSeen(const Entry& entry) const noexcept {
        return entry.seenFrame + 1 >= frame;
    }

    // Whether the world of a probe still holds it.
    [[nodiscard]] static bool isHeld(const Entry& entry) noexcept;
    void startNext();
    [[nodiscard]] Studio& getStudio(int resolution);

    // Bakes the environment of a probe when its light holds another one.
    void followEnvironment(Entry& entry, const RenderWorld3D& world);

    // Folds the bake of the frame into the place of the probe.
    void land(Entry& entry, const EnvironmentBaker3D::Bake& bake, int cubeSide, const math::Quat& rotation, float intensity);

    // The place of the light of a probe for a resolution, the one it has or another one of the right size, or of the largest smaller size with room.
    [[nodiscard]] std::optional<ProbeTiles3D::Tile> place(Entry& entry, int resolution);
    void releaseTile(Entry& entry);
    void draw(const Fold& fold);
    [[nodiscard]] static int countLevels(int side) noexcept;

    // The largest side of a first level, a power of 2, whose block fits a page.
    [[nodiscard]] int getLargestSide() const noexcept;

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    EnvironmentBaker3D& environments;
    LightLayers3D& layers;
    ProbeTiles3D& tiles;
    std::optional<graphics::Shader> shader;
    std::vector<Entry> entries;
    std::vector<Studio> studios;
    std::optional<Job> job;
    std::vector<Fold> folds;
    std::uint64_t frame = 0;
    double clock = 0.0;
    bool followsQuality = false;
};

} // namespace haylen::graphics3d
