#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "3d/graphics/AirTables3D.hpp"
#include "3d/graphics/CloudLayers3D.hpp"
#include "3d/graphics/SkyShader3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/ShaderPipeline.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The bakes of the environments that the views of the renderer draw, on the GPU: the sky of each environment drawn into a cube of half floats with its mip levels, the reflection cube that filters it by the reflection of GGX at a roughness for each of its levels, and the irradiance of its ambient light as nine spherical harmonics. An ambient light of one color or of two halves of a sky has harmonics that the baker works out itself, and the harmonics of any other sky come back from the GPU through a read a few frames later, while the frame stays incomplete. The cubes and the harmonics hold the sky without its rotation, which the views apply as they read them, so turning a sky bakes nothing. An environment bakes again when its sky or its ambient light changes, and one that no view drew for `kKeptFrames` frames lets its cubes go. A sky of an atmosphere that moves to another one, as with a sun that rises, bakes in the steps of `kFollowSteps` frames beside the cube that the views read, which its new cube replaces once it is whole, while its brightness follows at once. Clouds that drift ask for such a bake only once they passed by far enough, and the reflections of a sky with clouds then blend from one cube to the next over a few frames. One that jumps, as at a cut, bakes whole in one frame. A sky bakes once every program that draws it compiled in the background, so its first bake holds no frame, and an environment keeps the bake that it has until then. The sky of a shader follows its values, its textures, the sun and the moon in the same steps, and follows the time of the world only as often as its environment asks for it.
class EnvironmentBaker3D final {
  public:
    // What the lit surfaces of a view read of a baked environment: its reflection cube with the count of its mip levels, the light that takes what the cube holds to the light of the sky, its reflection intensity times that light, whether it gives ambient light, and the nine spherical harmonics of the illuminance of its ambient light in linear light times its ambient intensity, whose fourth numbers are 0, and the mean of that light over every direction, as radiance, before its ambient intensity. The revision counts the times that the cube took a sky, which tells a view that holds still that the environment changed. A bake is complete once its cube shows the whole of its sky, and follows while its cube or its ambient light are on their way to a sky that moved. The number tells one bake from another, and the steady revision leaves out the changes that the time alone made. A bake is pending while it shows the sky from before the programs that still compile, and changes while its ambient light or its cube are still those from before a change of its sky, for `kMaxChangingFrames` frames at most.
    struct Bake {
        gpu::Device::Image cube{};
        int levels = 0;
        float light = 1.0F;
        float reflectionIntensity = 0.0F;
        bool ambient = false;
        std::array<std::array<float, 4>, 9> irradiance{};
        math::Vec3 meanLight{};
        std::uint32_t revision = 0;
        std::uint32_t steadyRevision = 0;
        std::uint32_t number = 0;
        bool complete = false;
        bool follows = false;
        bool blends = false;
        bool pending = false;
        bool changes = false;
    };

    static constexpr std::uint64_t kKeptFrames = 120;

    // The frames that a bake which follows a sky takes, one for the sky with its harmonics and one for each face of the reflection cube, and the frames in which the ambient light then moves to the new one.
    static constexpr int kFollowSteps = 7;
    static constexpr int kBlendFrames = 8;

    // The frames that an image which stays waits at most for the light of a sky that changes, as many as four bakes that follow one another take. A sky that goes on changing for longer, as under a sun that moves all day, holds no image back.
    static constexpr int kMaxChangingFrames = 4 * (kFollowSteps + kBlendFrames);

    // The format of the cubes, which the device draws into, filters and makes the mip levels of where it bakes environments.
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba16Float;

    // Takes the tier of the renderer, whose clouds ask for fewer bakes on the portable one, and the side in texels of the shadow of a layer of clouds.
    EnvironmentBaker3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, Tier3D tier, int shadowSide);

    // Whether the device bakes environments, which needs `kFormat`.
    [[nodiscard]] static bool canBake(const gpu::Device::Capabilities& capabilities) noexcept;

    // Returns the bake of an environment for a view of the frame, which sees the sky of an atmosphere from its sight, while every other sky looks the same from everywhere, the clouds around the eye of the first view of the frame, and asks for a bake of its version when its cube holds another, which `bake` records before the views draw, so the cube of a first bake shows in the frame that asks for it once its programs are ready. An environment without a bake whose programs still compile returns nothing, as does a device that cannot bake.
    [[nodiscard]] std::optional<Bake> request(const lighting3d::Environment3D& environment, const SkySight3D& sight, std::uint64_t frame);

    // Whether the programs of a first bake of the environment still compile, which the call asks for, so a capture under its sky draws only once the sky can come with it. A device that cannot bake compiles none.
    [[nodiscard]] bool isCompiling(const lighting3d::Environment3D& environment);

    // Takes back a request of the frame whose sky nobody waits for, since its view goes on with the one that it had.
    void excuse(const lighting3d::Environment3D& environment, const SkySight3D& sight, std::uint64_t frame);

    // Returns the environment of an identifier whose light is ready and still kept, or nothing.
    [[nodiscard]] const lighting3d::Environment3D* findReady(std::uint32_t id) const noexcept;

    // Returns the sharp sky of an atmosphere for the background of a view of the frame, which `bake` draws before the views draw.
    [[nodiscard]] AirTables3D::Sky requestSky(const lighting3d::Environment3D::Atmosphere& atmosphere, const SkySight3D& sight, std::uint64_t frame) {
        return airTables.request(atmosphere, sight, frame);
    }

    // The layers of clouds of the skies of atmospheres, which `bake` draws first.
    [[nodiscard]] CloudLayers3D& getClouds() noexcept {
        return clouds;
    }
    [[nodiscard]] const CloudLayers3D& getClouds() const noexcept {
        return clouds;
    }

    // Bakes the sky of an environment without an atmosphere again that the frame asked for, whose textures took other pixels while its options stayed the same, such as render targets that drew again.
    void refresh(const lighting3d::Environment3D& environment);

    // Records the passes of the bakes that the frame asked for, once for each frame.
    void bake(std::uint64_t frame);

    // Whether an environment that the frame asked for waits for the harmonics of its first bake, which leaves the frame incomplete.
    [[nodiscard]] bool isWaiting(std::uint64_t frame) const noexcept;

    // Whether a bake that the frame asked for is on its way to a sky that moved, or changed after the views of the frame read it, so the next frame shows another light.
    [[nodiscard]] bool isFollowing(std::uint64_t frame) const noexcept;

    // Lets go of the cubes of the environments that no view asked for in the last `kKeptFrames` frames.
    void endFrame(std::uint64_t frame);

    // Lets go of the reads that wait on a GPU device that was lost, which `refill` asks for again.
    void forgetReads();

    // Bakes every environment again on the GPU device that replaced a lost one. An environment whose textures come back later bakes once more with them, and its ambient light stays meanwhile.
    void refill();

    // The harmonics of the illuminance of a bake for its sky turned by a rotation of length one, as the views of a turned sky read them, since the cubes and the harmonics of a bake hold the sky without its rotation.
    [[nodiscard]] static std::array<std::array<float, 4>, 9> turnIrradiance(const std::array<std::array<float, 4>, 9>& irradiance, const math::Quat& rotation) noexcept;

  private:
    // The nine harmonics of an ambient light.
    using Harmonics = std::array<std::array<float, 4>, 9>;

    // An environment with what its cubes and harmonics hold: its number, which tells the entry of a read, what its atmosphere is seen from, the options that its last bake takes, the frame that last asked for it, the sides and levels of its cubes, whether they hold a bake, what the next `bake` draws again, the count of the changes of its ambient light, which tells a read that a later one replaced, its harmonics of illuminance without its ambient intensity, the count of the bakes of its sky, the mip levels that the textures of its sky still lack, whether those textures wait for their pixels, the light that takes what its cubes hold to the light of its sky, whether its sky moved since the last bake that follows it began, the step that this bake is at, or 0 between two of them, the cube that it filters into, whether a read of its harmonics waits, whether its harmonics are shares of the light of its sky, the harmonics that its ambient light moves between with the frames that are left, the last frame in which its light changed after the views took it, the time of the world and the clouds around the eye that its last bake saw, and the frames that are left for its reflections to blend into the cube beside them. The sky of a shader adds the version of the shader that its cube took with the textures that it read, whether the programs of its sky still compile, whether the time that passed asks for a bake, whether the bake on its way follows the time alone, the count of the changes that did, the last frame that asked for it with the views of that frame that wait for its first light, and the frames in a row that its light was on its way to a sky that changed.
    struct Entry {
        lighting3d::Environment3D environment;
        std::uint32_t number = 0;
        SkySight3D sight{};
        lighting3d::Environment3D::Options baked{};
        std::uint32_t bakedVersion = 0;
        std::uint64_t usedFrame = 0;
        int resolution = 0;
        int sourceLevels = 0;
        int levels = 0;
        bool drawn = false;
        bool bakesSky = false;
        bool bakesHarmonics = false;
        bool harmonicsKnown = false;
        std::uint32_t harmonicsRequest = 0;
        graphics::GpuObject<gpu::Device::Image> source{};
        graphics::GpuObject<gpu::Device::Image> cube{};
        graphics::RenderTarget harmonics{};
        Harmonics irradiance{};
        std::uint32_t revision = 0;
        int missingLevels = 0;
        bool awaitsTextures = false;
        float light = 1.0F;
        bool skyMoved = false;
        int followStep = 0;
        graphics::GpuObject<gpu::Device::Image> followingCube{};
        bool awaitsHarmonics = false;
        bool holdsShares = false;
        Harmonics blendedFrom{};
        Harmonics blendedTo{};
        int blendFrames = 0;
        std::uint64_t changedFrame = 0;
        double bakedTime = 0.0;
        CloudLayers3D::Places bakedClouds{};
        int cubeBlend = 0;
        std::uint32_t shaderVersion = 0;
        std::vector<graphics::Texture> shaderTextures{};
        bool awaitsPrograms = false;
        bool timePassed = false;
        bool followsTime = false;
        std::uint32_t timedRevisions = 0;
        std::uint64_t awaitedFrame = 0;
        int waiters = 0;
        int changingFrames = 0;
    };

    // The blocks of the bake, whose numbers `environment3d.glsl` describes.
    struct TurnBlock {
        std::array<float, 4> turn{};
    };

    struct FaceBlock {
        std::array<float, 4> settings{};
    };

    struct AnalyticBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> color{};
        std::array<float, 4> zenith{};
        std::array<float, 4> horizon{};
        std::array<float, 4> ground{};
        std::array<std::array<float, 4>, 6> debug{};
    };

    struct AtmosphereBlock {
        std::array<float, 4> settings{};
    };

    struct SourceBlock {
        std::array<float, 4> settings{};
    };

    struct FilterBlock {
        std::array<float, 4> settings{};
    };

    struct HarmonicsBlock {
        std::array<float, 4> settings{};
    };

    // The bindings of the programs of the bake: the block of the turn of the vertex stage, the block of the face and the block of each program.
    static constexpr int kTurnBlock = 1;
    static constexpr int kFaceBlock = 0;
    static constexpr int kProgramBlock = 2;

    // The scales of the harmonics of second order in the order xy, yz, 3z^2 - 1, xz and x^2 - y^2.
    static constexpr std::array<float, 5> kSecondOrder{1.092548F, 1.092548F, 0.315392F, 1.092548F, 0.546274F};

    // The values of the first two harmonics that the irradiance of a sky of two halves needs, the constant one and the one along the up axis.
    static constexpr float kConstantHarmonic = 0.282095F;
    static constexpr float kUpHarmonic = 0.488603F;

    // The side of the faces that the integral of the harmonics reads at most, which a larger sky reads at the mip level of that side.
    static constexpr int kHarmonicsSide = 32;

    // How far the eye of an atmosphere rises or sinks, in meters or as a share of its height, before the light of the sky that it stands in bakes again.
    static constexpr double kNearMeters = 50.0;
    static constexpr double kNearShare = 0.05;

    // The share of the brightest light of a gradient past which a change of its colors counts as a jump, such as a cut from day to night, while the steps of a day stay below it.
    static constexpr float kGradientJump = 0.5F;

    // How far the clouds pass by in the sky before it bakes again, in radians, with the least seconds of the world between two of those bakes, and the frames in which the reflections blend into the new cube.
    struct CloudPace {
        double angle = 0.0;
        double seconds = 0.0;
        int blendFrames = 0;
    };

    // One degree on the modern tier and four on the portable one, whose GPU has less time to spare.
    static constexpr CloudPace kModernClouds{.angle = 0.01745329, .seconds = 1.0, .blendFrames = 8};
    static constexpr CloudPace kPortableClouds{.angle = 0.06981317, .seconds = 4.0, .blendFrames = 4};

    [[nodiscard]] Entry& find(const lighting3d::Environment3D& environment, const SkySight3D& sight, std::uint64_t frame);

    // Takes what an atmosphere is seen from, with the light that takes its cubes and its harmonics to the light of that sky.
    static void takeSight(Entry& entry, const SkySight3D& sight);
    [[nodiscard]] static float getSkyLight(const Entry& entry) noexcept;

    // Whether the world of an entry ran for some seconds since the last bake of its sky, or started its time over, which paces what changes a sky all the time. A paused world bakes nothing.
    [[nodiscard]] static bool hasPassed(const Entry& entry, double seconds) noexcept;

    // The sight that a sky depends on, which is empty for a sky that looks the same from everywhere.
    [[nodiscard]] static SkySight3D getPlace(const lighting3d::Environment3D::Options& options, const SkySight3D& sight);

    // The programs of the package that the bakes run, in the order of `kPrograms`.
    enum class Program : std::uint8_t {
        Analytic,
        Panorama,
        Cube,
        Filter,
        Harmonics,
        Faces,
        Atmosphere,
        AtmosphereClouds,
        Blend,
    };

    static constexpr std::array<std::string_view, 9> kPrograms{"environment3d_analytic", "environment3d_panorama", "environment3d_cube", "environment3d_filter", "environment3d_harmonics", "environment3d_faces", "environment3d_atmosphere", "environment3d_atmosphere_clouds", "environment3d_cube"};

    // Starts to compile what draws a sky, its shader or the programs of the package with the tables of its air and its clouds, and returns whether the bake takes the newest options of the entry, which programs that compiled let it do. An entry with a bake keeps it as long as they compile, and for good when a shader fails.
    [[nodiscard]] bool takePrograms(Entry& entry, const lighting3d::Environment3D::Options& options);
    [[nodiscard]] bool takeShader(Entry& entry, const lighting3d::Environment3D::Options& options);

    // Whether every program that a bake of the options runs compiled, each of which the first call starts.
    [[nodiscard]] bool areProgramsReady(const lighting3d::Environment3D::Options& options);

    // The program that draws the sky of the options into its cube, which a sky of a shader has none of.
    [[nodiscard]] static Program getSourceProgram(const lighting3d::Environment3D::Options& options) noexcept;

    // Whether a sharp reflection of the sky shows a picture, whose cubes blend from one to the next on a device that can.
    [[nodiscard]] bool blendsCubes(const lighting3d::Environment3D::Options& options) const noexcept;
    void takeShaderTextures(Entry& entry);

    // Counts a view that a bake keeps waiting in the frame.
    static void countWaiter(Entry& entry, std::uint64_t frame) noexcept;
    [[nodiscard]] static Bake makeBake(const Entry& entry, const lighting3d::Environment3D::Options& options, std::uint64_t frame);

    // Takes where the clouds stand around the eye of a sight, and asks for a bake once they passed by far enough.
    void followClouds(Entry& entry, const SkySight3D& sight) const;

    // Keeps the ambient light of an entry as bright as it is while the light of its sky changes, until the harmonics of the new sky arrive.
    static void holdIrradiance(Entry& entry) noexcept;
    void prepareImages(Entry& entry, int resolution);
    [[nodiscard]] graphics::GpuObject<gpu::Device::Image> makeReflectionCube(const Entry& entry);

    // Whether the options take an entry from the sky that it holds to one near it, with the same size and kind of ambient light, which a bake follows over frames.
    [[nodiscard]] static bool canFollow(const Entry& entry, const lighting3d::Environment3D::Options& options, const SkySight3D& sight) noexcept;

    // Whether the light of a color of a gradient changed by more than `kGradientJump` of the brightest light of both skies.
    [[nodiscard]] static bool hasJumped(const lighting3d::Environment3D::Options& before, const lighting3d::Environment3D::Options& now) noexcept;
    [[nodiscard]] static bool isFollowing(const Entry& entry, std::uint64_t frame) noexcept;

    // Whether the ambient light or the cube of an entry are still those from before a change of its sky, which the next bake or the one on its way brings.
    [[nodiscard]] static bool isChanging(const Entry& entry, std::uint64_t frame) noexcept;

    // The textures that the sky of an entry reads, or none for a sky that the baker draws by itself.
    [[nodiscard]] static std::span<const graphics::Texture> getTextures(const Entry& entry) noexcept;

    // Whether a texture of the sky of an entry lost its pixels with a GPU device and waits for them.
    [[nodiscard]] static bool isEmptied(const Entry& entry) noexcept;

    // The mip levels larger than the loaded ones that the faces of the cube of an entry would show of the streamed textures of its sky, added up, which it asks for.
    [[nodiscard]] int askLevels(const Entry& entry) const;
    void bakeEntry(Entry& entry, std::uint64_t frame);

    // Takes the next step of the bake that follows the sky of an entry, and moves its ambient light and its reflections one frame on.
    void followSky(Entry& entry, std::uint64_t frame);
    void blendCube(Entry& entry, std::uint64_t frame);
    static void showCube(Entry& entry, std::uint64_t frame) noexcept;
    // Counts a change of the cube, and apart those that the time alone made.
    static void countRevision(Entry& entry) noexcept;
    static void blendIrradiance(Entry& entry, std::uint64_t frame) noexcept;
    void drawSky(Entry& entry, std::uint64_t frame);
    void drawSource(const Entry& entry, int face, const AirTables3D::Sky& sky);
    void applyAtmosphereBindings(const Entry& entry, const AirTables3D::Sky& sky) const;
    void filterLevel(const Entry& entry, gpu::Device::Image cube, int level, int face);
    void drawHarmonics(Entry& entry);

    // Reads the harmonics back, which the ambient light takes at once or, for a bake that follows its sky, moves to over the frames.
    void readHarmonics(Entry& entry, bool blends);
    void applyAnalyticBindings(const lighting3d::Environment3D::Options& options) const;
    [[nodiscard]] graphics::ShaderPipeline& getProgram(Program program);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Program program);
    void beginPass(gpu::Device::Image image, int level, int face, int side, gpu::Device::Load load);
    void beginFace(gpu::Device::Image image, int level, int face, int side, gpu::Device::Pipeline pipeline, gpu::Device::Load load = gpu::Device::Load::DontCare);
    [[nodiscard]] static FaceBlock makeFaceBlock(int face, int side) noexcept;

    // Whether the ambient light of an environment is the light of its sky, which the GPU adds up.
    [[nodiscard]] static bool takesSkyLight(const lighting3d::Environment3D::Options& options) noexcept;

    // Sets the irradiance of an entry whose ambient light the baker works out itself and tells whether it did.
    [[nodiscard]] static bool workOutIrradiance(Entry& entry);
    [[nodiscard]] static std::array<float, 4> toLinear(math::Color color, float scale) noexcept;

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    // The pipeline of each program in the order of `kPrograms`, made as the first environment asks for one.
    std::vector<graphics::ShaderPipeline> pipelines;
    std::vector<Entry> entries;
    std::uint64_t bakedFrame = 0;
    std::uint32_t lastNumber = 0;
    AirTables3D airTables;
    CloudLayers3D clouds;
    CloudPace pace;
    SkyShader3D skyShaders;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
