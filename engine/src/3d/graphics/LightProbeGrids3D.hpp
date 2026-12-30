#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/LightLayers3D.hpp"
#include "3d/graphics/LiveProbes3D.hpp"
#include "3d/graphics/ProbeFace3D.hpp"
#include "3d/graphics/ProbeRays3D.hpp"
#include "3d/graphics/ProbeTiles3D.hpp"
#include "3d/graphics/WorldChanges3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The light of the grids of light probes that the views of the renderer see. One grid captures at a time: the faces of a batch of its probes draw as views of the world, and the frame after them turns their light into spherical harmonics in a block of the pages of the light. Each pass over the grid fills a block beside the one that the views read, which takes its place once it holds every probe, so no surface shows a grid half done. Baked probes fill their block at once. A grid that follows its world takes its light from rays instead, which gather it in a buffer that the frame draws into the block, with maps of what each probe sees beside it, so its light passes through no wall.
class LightProbeGrids3D final {
  public:
    // Where a view reads the light of a level of a grid: its box in the world and whether the light fades over its last cells, the layer, the corner of its block, how many heights of probes stand over each other there and the counts of its probes, with a revision that grows with everything that lands there, and for a grid that follows its world the corner of the maps of what its probes see with the maps of a row and their layer. A grid that captures its first light is dark for its own captures, since the light that its probes would add has not come yet.
    struct Light {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{};
        bool fadesInside = false;
        int layer = 0;
        int x = 0;
        int y = 0;
        int rows = 0;
        std::array<int, 3> counts{};
        std::array<int, 4> maps{};
        bool dark = false;
        std::uint32_t revision = 0;
    };

    // The largest grid whose first light the first complete frame of the app waits for, in probes.
    static constexpr int kMaxAwaitedProbes = 512;

    // The same for a grid that follows its world with all of its levels, whose rays gather many probes in a frame.
    static constexpr int kMaxAwaitedLiveProbes = 8192;

    // The rays of a frame count so many times until the app shows its first complete frame.
    static constexpr int kFirstRays = 4;

    // The frames without a ray after which a grid in sight takes one turn before the grids of a higher priority.
    static constexpr int kMostWaitingFrames = 30;

    LightProbeGrids3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, LightLayers3D& lightLayers, ProbeTiles3D& places) noexcept;

    // Starts a frame, which lets go of the grids that left their worlds and of the images of captures that none used for a while.
    void beginFrame(std::uint64_t value);

    // The faces that the frame draws of the capture that runs, or of the next one of the grids that the frame before saw: those without light first, and then the one whose last capture is the oldest. A whole capture draws as many probes as a frame may, whatever its grid asks for.
    [[nodiscard]] std::vector<ProbeFace3D> takeFaces(bool whole);

    // Hears how a face that the frame drew ended, which draws again when it waited for a pipeline.
    void finishFace(std::size_t index, bool waited) noexcept;

    // Ends the capture that runs with the sentence that says why its grid cannot draw, which the log keeps, and leaves the grid without light until its options change.
    void fail(std::string_view reason);

    // The light of a level of a grid for a view of the frame, or nothing while it has none. The view of a face of a capture reads the grids too, but keeps none of them in sight.
    [[nodiscard]] std::optional<Light> request(const std::shared_ptr<RenderWorld3D>& world, const RenderWorld3D::LightProbeGrid& held, int level, bool captures);

    // The levels of a grid that the device lights, which is the first one alone where no rays go.
    [[nodiscard]] static int getLevelCount(const lighting3d::LightProbeGrid3D& grid, const gpu::Device::Capabilities& capabilities) noexcept {
        return canFollow(capabilities) ? grid.getLevelCount() : 1;
    }

    // Whether the device lights the grids that follow their worlds by rays, where any other one captures them by their interval.
    [[nodiscard]] static bool canFollow(const gpu::Device::Capabilities& capabilities) noexcept;

    // Whether the grid follows its world, so the rays of the frame need the scene of that world.
    [[nodiscard]] bool isFollowing(const RenderWorld3D& world, const RenderWorld3D::LightProbeGrid& held) noexcept;

    // The place in the world of its first live grid that takes its light from captures, since the device sends it no rays, or nothing without one.
    [[nodiscard]] std::optional<math::Vec3> findCapturedLive(const RenderWorld3D& world) const noexcept;

    // Tells the live grids of the world that take their light from captures what changed in it, which starts their captures again. It runs in every frame that draws the world, after the views asked for their grids and before the renderer clears the changes of the world, and takes the digests that `WorldChanges3D::follow` does.
    void followChanges(const RenderWorld3D& world, std::uint64_t surroundings, core::FunctionRef<std::uint64_t(const Material3D&)> digest);

    // Plans the rays of the grids in sight that follow their worlds, at most so many in the frame, those of the highest priority first and then those whose last rays lie longest ago. A grid that got no ray for `kMostWaitingFrames` frames takes one turn before all of them, so a grid of a higher priority never keeps the light of another one old. The wide levels send their rays through the volumes of voxels of the frame that hold them. Runs once the scenes of the worlds are up to date and the volumes planned their blocks.
    void planRays(std::span<const LiveProbes3D::World> worlds, const RadianceVolumes3D& volumes, int raysPerFrame, bool first);

    // Starts the light over of the grids whose rays or moves the frame planned and never sent, since it failed, while they go on showing what they had.
    void dropRays() noexcept;

    // The rays that the frame sends.
    [[nodiscard]] int getRayCount() const noexcept {
        return rayCount;
    }

    // The grids in sight that ask to follow a world whose scene the device cannot hold.
    [[nodiscard]] std::size_t countUntraced() const noexcept;

    // Sends the rays of the frame, and draws their light, the light of the faces that drew in the frame before and the light of baked probes into the blocks of their grids.
    void render();

    // Whether a grid that a view of the frame sees and that is small enough to wait for has no light yet.
    [[nodiscard]] bool isWaiting() const noexcept;

    // The grids that views of the frame see without light, since the pages have no room for them.
    [[nodiscard]] std::size_t countRefused() const noexcept;

    // Moves the clock of the intervals, in the frames that draw nothing too.
    void advance(double seconds) noexcept {
        clock += seconds;
    }

    // Whether a capture runs or a grid that the last drawn frame saw has one to draw or rays to send.
    [[nodiscard]] bool isCapturing() const noexcept;

    // Captures every grid again, since its light went with its GPU device.
    void forget() noexcept;

  private:
    static constexpr std::size_t kFaces = ProbeFace3D::kFaces;
    static constexpr std::size_t kMaxBatch = lighting3d::LightProbeGrid3D::kMaxProbesPerFrame;

    // The texels that hold the light of a probe: seven of the harmonics fill the colors of one each, and the other two and the weight of the probe their alphas.
    static constexpr int kTexels = 7;

    // The height in texels that the heights of a grid fill before the next ones go into a column beside them.
    static constexpr int kColumnHeight = 256;

    static constexpr std::string_view kGatherProgram = "probe3d_gather";
    static constexpr std::string_view kCopyProgram = "probe3d_copy";
    static constexpr std::uint64_t kKeptFrames = 120;

    // The passes without a change after which a live grid rests. Every pass lights its faces with the light of the one before it, so the light of a lamp that went out fades from pass to pass, and after so many less than a thousandth of it is left where the surfaces throw back eight tenths.
    static constexpr int kSteadyPasses = 32;

    // What a capture shows: the box of its grid, the options that change it and the refreshes that the app asked for so far.
    struct Subject {
        math::DVec3 place{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{};
        std::array<int, 3> counts{};
        int resolution = 0;
        int bounces = 0;
        std::uint32_t layers = 0;
        float nearPlane = 0.0F;
        float farPlane = 0.0F;
        math::Color clearColor{};
        std::uint64_t refreshes = 0;

        // Whether another subject differs in anything but its place and its rotation.
        [[nodiscard]] bool isSameBut(const Subject& other) const noexcept {
            return size == other.size && counts == other.counts && resolution == other.resolution && bounces == other.bounces && layers == other.layers && nearPlane == other.nearPlane && farPlane == other.farPlane && clearColor == other.clearColor && refreshes == other.refreshes;
        }
    };

    // A block of the light of a grid and the counts of the probes that it holds.
    struct Block {
        ProbeTiles3D::Tile tile{};
        std::array<int, 3> counts{};
        int rows = 0;
    };

    // The maps of what the probes of a grid see, with the maps of a row.
    struct Maps {
        ProbeTiles3D::Tile tile{};
        int perRow = 0;
    };

    // The place of the light of a level in the pages.
    struct Shown {
        std::optional<Block> block{};
        std::optional<Maps> maps{};
    };

    // The middle of a level of a grid in the world, which moves by whole cells of the level, with that cell.
    struct Middle {
        math::DVec3 place{};
        math::Vec3 cell{};
    };

    // The light of a grid that follows its world: its probes once the rays gather them, the light of its levels past the first one, the frame that sent its last rays, the frames in sight since then in which it had light to gather, and whether the world gives no surface that a ray meets, holds more than the device traces, or has yet to come.
    struct Following {
        std::unique_ptr<LiveProbes3D> probes{};
        std::vector<Shown> wider{};
        std::uint64_t servedFrame = 0;
        int waitedFrames = 0;
        bool empty = false;
        bool untraced = false;
        bool waits = true;
    };

    // A grid that a view saw: its world, its turn there and its options as the last view saw them with the middles of its levels, the frame of that view, what it shows now and what its light holds, the time its last capture started, and its block, which holds light once a pass over the grid or its baked probes filled it. A grid that failed waits for other options, and one that found no room in the pages also for a block that leaves them. The block of a grid that follows its world has maps beside it.
    struct Entry {
        std::weak_ptr<RenderWorld3D> world{};
        const RenderWorld3D* address = nullptr;
        std::uint64_t turn = 0;
        lighting3d::LightProbeGrid3D grid{};
        std::array<Middle, lighting3d::LightProbeGrid3D::kMaxLevels> middles{};
        std::uint64_t seenFrame = 0;
        Subject subject{};
        std::optional<Subject> captured{};
        std::optional<lighting3d::LightProbes3D> baked{};
        double startedAt = 0.0;
        std::optional<Block> block{};
        std::optional<Maps> maps{};
        std::optional<Following> following{};
        bool failed = false;
        std::optional<std::uint64_t> refusedAt{};
        std::uint32_t revision = 0;

        // The passes that a capture went over the grid since the last change of what it sees.
        int steadyPasses = 0;
    };

    // The images of the faces of the captures of one resolution, six for each probe of a batch.
    struct Studio {
        int resolution = 0;
        std::vector<graphics::RenderTarget> faces{};
        std::uint64_t usedFrame = 0;
    };

    // The capture that runs: the grid by its world and its turn, what it captures, when it started, the passes that are left, the block that the pass fills, the first probe of the batch with the count of its probes, and the faces of the batch that drew.
    struct Job {
        const RenderWorld3D* address = nullptr;
        std::uint64_t turn = 0;
        Subject subject{};
        double startedAt = 0.0;
        int passes = 1;
        std::optional<Block> block{};
        std::size_t next = 0;
        std::size_t batch = 0;
        std::array<bool, kMaxBatch * kFaces> drawn{};

        // Whether nothing changed since the pass began.
        bool steady = true;
    };

    // The changes of a world whose live grids take their light from captures.
    struct Watch {
        const RenderWorld3D* address = nullptr;
        WorldChanges3D changes{};
    };

    // The light of a probe that the frame gathers from its faces, which it keeps until then, into its texels.
    struct Gather {
        Block block{};
        std::size_t probe = 0;
        std::array<graphics::Texture, kFaces> faces{};
        int resolution = 0;
        math::Quat rotation = math::Quat::identity();
    };

    // The light of baked probes that the frame copies into their block.
    struct Copy {
        ProbeTiles3D::Tile tile{};
        graphics::Texture texels{};
    };

    struct GatherBlock {
        std::array<float, 4> turn{};
        std::array<float, 4> settings{};
    };

    [[nodiscard]] Entry* find(const RenderWorld3D* world, std::uint64_t turn) noexcept;
    [[nodiscard]] static Subject getSubject(const RenderWorld3D& world, const RenderWorld3D::LightProbeGrid& held) noexcept;

    // Puts the levels of a grid around its position. A grid of one level stands at it, and each of several levels goes along by whole cells once the position is `kLevelSlack` of a cell away from its middle.
    static void placeLevels(Entry& entry, const math::DVec3& position) noexcept;

    // The middle of a level along an axis for a grid at a position, on the nearest whole cell when the level goes along or stands anew.
    [[nodiscard]] static double follow(double middle, double position, float cell, bool anew) noexcept;

    // The box of a level of a grid in its world, where its light goes. A capture stands at the position of its grid, whatever levels the rays would light.
    [[nodiscard]] static Light makeLight(const Entry& entry, const RenderWorld3D& world, const RenderWorld3D::LightProbeGrid& held, int level) noexcept;

    // Whether rays light the grid of an entry.
    [[nodiscard]] bool isFollowing(const Entry& entry) const noexcept {
        return entry.following && !entry.following->untraced;
    }

    // Whether the rays of a grid have light to gather, or wait for a scene to gather it from.
    [[nodiscard]] bool isGathering(const Entry& entry) const noexcept;

    // Whether a live grid takes its light from captures.
    [[nodiscard]] bool isCapturedLive(const Entry& entry) const noexcept {
        return entry.grid.update == lighting3d::LightProbeGrid3D::Update::Live && !entry.grid.probes && !isFollowing(entry);
    }

    // Starts the count of the passes without a change over.
    void disturb(Entry& entry) noexcept;

    // Whether a grid moved or turned between two subjects. A place moves by less than a millimeter when the origin of its world does, so only a longer way counts as a move.
    [[nodiscard]] static bool hasMoved(const Subject& from, const Subject& to) noexcept;

    // Whether the grid has something new to capture.
    [[nodiscard]] bool isDue(const Entry& entry) const noexcept;

    // Whether the pages had no room for the light of a grid and nothing left them since.
    [[nodiscard]] bool isRefused(const Entry& entry) const noexcept {
        return entry.refusedAt == tiles.getVacancies();
    }

    // Whether the last drawn frame saw a grid.
    [[nodiscard]] bool isSeen(const Entry& entry) const noexcept {
        return entry.seenFrame + 1 >= frame;
    }

    // Whether the world of a grid still holds it.
    [[nodiscard]] static bool isHeld(const Entry& entry) noexcept;
    void startNext();

    // Ends the capture that runs without its light.
    void drop();

    // Gathers the light of a batch whose faces all drew, and hands the block to the views once the pass filled it.
    void settle();
    void finishPass(Entry& entry);
    [[nodiscard]] Studio& getStudio(int resolution, std::size_t probes);

    // Fills the block of a grid with its baked probes.
    void followBaked(Entry& entry);

    // Gives the light of the rays its block and its maps once it shows.
    void showRays(Entry& entry);
    [[nodiscard]] std::optional<Block> take(const std::array<int, 3>& counts);
    [[nodiscard]] std::optional<Maps> takeMaps(const std::array<int, 3>& counts);
    void release(std::optional<Block>& block);
    void release(std::optional<Maps>& maps);

    // Gives back the place of the light of every level of a grid.
    void releaseLight(Entry& entry);
    void releaseWider(Following& following);

    // Whether the light of the rays has a place for every level of its grid.
    [[nodiscard]] static bool hasPlaces(const Entry& entry) noexcept;

    // Where the light of a level of a grid lies in the pages, if it does.
    [[nodiscard]] static Shown getShown(const Entry& entry, int level) noexcept;

    // Keeps a block of the light in its place, or lets go of it once another one stands there.
    template <typename Placed> void keep(std::optional<Placed>& placed) noexcept;

    // The first texel of a probe in its page, whose other texels follow at steps of the count of the probes along the x axis.
    [[nodiscard]] static std::array<int, 2> getTexel(const Block& block, std::size_t probe) noexcept;
    void draw(const Gather& gather);
    void draw(const Copy& copy);

    // Draws the light of the rays that the frame gathered for a level into its block and its maps, in the passes that `openPage` opens.
    template <typename OpenPage> void drawRays(LiveProbes3D& probes, int level, const Block& block, const Maps& maps, const OpenPage& openPage);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    LightLayers3D& layers;
    ProbeTiles3D& tiles;
    std::optional<graphics::Shader> shader;
    std::vector<Entry> entries;
    std::vector<Studio> studios;
    std::vector<Watch> watches;
    std::vector<WorldChanges3D::Reach> reaches;
    std::optional<Job> job;
    std::vector<Gather> gathers;
    std::vector<Copy> copies;
    std::optional<ProbeRays3D> rays;
    std::vector<std::pair<Entry*, const LiveProbes3D::World*>> served;
    int rayCount = 0;

    // Whether a lost device took the light of the grids, which the rays then gather again as they do before the app shows.
    bool lost = false;
    std::uint64_t frame = 0;
    double clock = 0.0;
};

} // namespace haylen::graphics3d
