#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// A 3D camera at a position in meters, turned by a rotation, which looks along its negative z axis with y up. Its view covers the viewport, a part of the destination it draws into, and the projection takes the aspect of that part every time it is asked, so a window that changes size or density never stretches the view. The fields take any value, and the methods that use them throw `std::invalid_argument` with a sentence for a value they cannot use.
class Camera3D final {
  public:
    // A perspective with a field of view, an orthographic view of a size in meters, a frustum whose edges are angles of their own, such as the view of one eye of a headset, or the view through a physical screen from the position of the camera, whose corners in the world give the edges and the orientation of the view, as a display that follows the head of a person does.
    enum class Projection : std::uint8_t {
        Perspective,
        Orthographic,
        Frustum,
        Screen,
    };

    // The eyes of a stereo camera.
    enum class Eye : std::uint8_t {
        Left,
        Right,
    };

    // How a stereo view shows its two eyes on one display: side by side or top and bottom, each eye squeezed into its half, as 3D televisions and video players take them, red and cyan for glasses of those colors, or both eyes at full size in alternate columns of pixels, as a display with a parallax barrier or lenses shows them without glasses, or in alternate rows, as a passive 3D display with polarized glasses does.
    enum class StereoLayout : std::uint8_t {
        SideBySide,
        TopAndBottom,
        Anaglyph,
        ParallaxBarrier,
        InterlacedLines,
    };

    // The axis that keeps the field of view, the orthographic size and the sensor of a physical camera while the aspect changes, with the other axis following the aspect.
    enum class FovAxis : std::uint8_t {
        Vertical,
        Horizontal,
    };

    // What the view holds before it draws: the clear color and the farthest depth, the clear color with the background image over it where no surface lies, the farthest depth over what the destination holds, or what the view drew last.
    enum class Clear : std::uint8_t {
        Color,
        Image,
        Depth,
        None,
    };

    // How the view draws its blended surfaces that write no depth: sorted from back to front, each over what lies behind it, or weighted, where each one adds its light weighed by its alpha and its distance into images of its own in any order, which a pass then lays over the view, so crossing and interleaved surfaces need no order.
    enum class Transparency : std::uint8_t {
        Sorted,
        Weighted,
    };

    // How the background image fills the view: stretched to its size, covering it with its aspect kept and its edges cut, or contained in it with its aspect kept and the clear color in the bars around it.
    enum class BackgroundFit : std::uint8_t {
        Stretch,
        Cover,
        Contain,
    };

    // The look of the curve of AgX: its base, punchy with more contrast and saturation, or golden with warm highlights and calmer colors.
    enum class AgxLook : std::uint8_t {
        Base,
        Punchy,
        Golden,
    };

    // The edges of a frustum projection as angles from the direction the camera looks along, negative to the left and below.
    struct Edges {
        float left = -math::Math::kPi / 4.0F;
        float right = math::Math::kPi / 4.0F;
        float bottom = -math::Math::kPi / 4.0F;
        float top = math::Math::kPi / 4.0F;

        friend bool operator==(const Edges&, const Edges&) = default;
    };

    // A camera of the real world: the focal length of its lens and the size of its sensor in millimeters, which give the field of view, and the f-number of its aperture, the seconds its shutter stays open and its sensitivity, which give its exposure. The defaults are a lens of 50 mm on a full frame sensor at f/16, 1/100 s and ISO 100, which exposes a scene under the sun.
    struct Physical {
        float focalLength = 50.0F;
        math::Vec2 sensor{36.0F, 24.0F};
        float aperture = 16.0F;
        float shutterTime = 0.01F;
        float iso = 100.0F;

        // Returns the exposure value at ISO 100 of the settings. Throws `std::invalid_argument` as `check` does.
        [[nodiscard]] float getEv100() const;

        // Throws `std::invalid_argument` for a setting that is not a finite number above 0.
        void check() const;

        friend bool operator==(const Physical&, const Physical&) = default;
    };

    // A rectangle of the world in meters, such as a screen or a wall of a projection room, by three of its corners. The default is a screen of 1.6 by 0.9 meters around the origin that faces positive z.
    struct Screen {
        math::Vec3 lowerLeft{-0.8F, -0.45F, 0.0F};
        math::Vec3 lowerRight{0.8F, -0.45F, 0.0F};
        math::Vec3 upperLeft{-0.8F, 0.45F, 0.0F};

        // How far from a right angle the two edges may meet, as the cosine of the angle between them.
        static constexpr float kRightAngleTolerance = 1e-3F;

        // Throws `std::invalid_argument` for corners that are not finite or do not form a rectangle.
        void check() const;

        friend bool operator==(const Screen&, const Screen&) = default;
    };

    // The grading of the colors of the view around its curve, whose defaults change nothing. Before the curve, in the light of the view: the white balance, which gives the light of the color temperature in kelvin, from 1667 to 25000, the color of light of 6504 kelvin, close to the white of sRGB, as the white balance of a camera does, with a tint from -1, toward green, to 1, toward magenta, then the turn of every hue in radians around the gray axis, the saturation around the gray of the same luminance and the contrast as a factor of the stops away from middle gray. After the curve, in the colors of the screen: the brightness as a factor, the lift that raises the darks, the gamma of the middle tones and the gain of the lights, each for red, green and blue, and last a color table, a volume texture that the asset `colorLut` reads from a `.cube` or `.3dl` file or a strip of tiles, mixed in by its strength from 0 to 1.
    struct Grading {
        // The color temperature in kelvin that changes nothing.
        static constexpr float kNeutralTemperature = 6504.0F;
        static constexpr float kMinTemperature = 1667.0F;
        static constexpr float kMaxTemperature = 25000.0F;

        float temperature = kNeutralTemperature;
        float tint = 0.0F;
        float hue = 0.0F;
        float saturation = 1.0F;
        float contrast = 1.0F;
        float brightness = 1.0F;
        math::Vec3 lift{};
        math::Vec3 gamma{1.0F, 1.0F, 1.0F};
        math::Vec3 gain{1.0F, 1.0F, 1.0F};
        graphics::Texture lut{};
        float lutStrength = 1.0F;

        [[nodiscard]] bool isNeutral() const noexcept;

        // The matrix that takes the white balance, the hue and the saturation in one step, on linear light with the primaries of sRGB.
        [[nodiscard]] math::Mat3 getLightMatrix() const;

        // Throws `std::invalid_argument` for a temperature outside its range, a tint outside -1 to 1, a saturation, brightness or gain below 0, a contrast or gamma not above 0, a value that is not finite, a color table that is no volume texture with as many slices as its side, or a strength of the table outside 0 to 1.
        void check() const;

        friend bool operator==(const Grading&, const Grading&) = default;

      private:
        // The chromaticity of a light of the color temperature on the locus of Planck, with the tint moving it toward green.
        [[nodiscard]] static math::Vec2 getWhite(float kelvin, float shift) noexcept;
        [[nodiscard]] static math::Mat3 getAdaptation(math::Vec2 from, math::Vec2 to);
    };

    // The automatic exposure of the view, which measures the average light of the image of the view, without the exposure that this grants, and moves the exposure frame by frame toward the one that takes that light to middle gray, offset by the compensation in stops. It moves at most `speedUp` stops each second toward a brighter image and `speedDown` toward a darker one, the way an eye adapts, and stays within `minStops` and `maxStops` of the exposure of the camera, which still sets the light that the view draws in.
    struct AutoExposure {
        float minStops = -4.0F;
        float maxStops = 4.0F;
        float compensation = 0.0F;
        float speedUp = 3.0F;
        float speedDown = 1.0F;

        // Throws `std::invalid_argument` for stops that are not finite or whose least lies above their most, or speeds that are not finite numbers above 0.
        void check() const;

        friend bool operator==(const AutoExposure&, const AutoExposure&) = default;
    };

    // Two eyes apart by the separation in meters along the right axis of the camera, whose views meet at the convergence distance in meters, where things show at the same place for both eyes, laid out on the display by the layout. A screen projection meets at its screen. The left eye takes the left or upper half, the red, and the first column or row from the left or the top of the display, and swapping the eyes gives them to the right eye, for a display or glasses that take them the other way around.
    struct Stereo {
        float eyeSeparation = 0.064F;
        float convergence = 2.0F;
        StereoLayout layout = StereoLayout::SideBySide;
        bool swapEyes = false;

        // Throws `std::invalid_argument` for a separation or a convergence that is not a finite number above 0.
        void check() const;

        friend bool operator==(const Stereo&, const Stereo&) = default;
    };

    // The image that a view whose camera clears to an image shows behind its surfaces, as light of its colors times the intensity, which the exposure and the tone mapping of the view take as they take the light of an unlit surface.
    struct Background {
        graphics::Texture image{};
        BackgroundFit fit = BackgroundFit::Cover;
        float intensity = 1.0F;

        // Throws `std::invalid_argument` for an image that is no flat texture or an intensity that is not a finite number of at least 0.
        void check() const;

        friend bool operator==(const Background&, const Background&) = default;
    };

    // The pixels that an effect of the post chain changes: those whose nearest opaque or masked surface belongs to an instance whose layers share a bit with `layers` and, when `stencil` holds a value, whose stencil equals it, or every other pixel with `invert`. The edges of the mask keep the antialiasing of the view, and the effect mixes its result with its input by the mask.
    struct PostMask {
        std::uint32_t layers = 0xFFFFFFFFU;
        std::optional<std::uint8_t> stencil{};
        bool invert = false;

        friend bool operator==(const PostMask&, const PostMask&) = default;
    };

    // One effect of the post chain of the view: the name it took with `Renderer3D::addPostEffect`, the settings that the camera gives it, a value of the options type of the effect, such as `Bloom3D::Options`, which the effect draws the views of the camera with in place of its own options, or none to leave it with its own, and the mask of the pixels it changes, or none to change them all.
    struct PostEffect {
        std::string name;
        PostSettings3D settings{};
        std::optional<PostMask> mask{};

        friend bool operator==(const PostEffect&, const PostEffect&) = default;
    };

    // The post chain of the view, from its light to the colors it writes. The effects run on the light of the view in order, each a built-in effect or one of a plugin, those of the scene before the antialiasing and those of the lens after it.
    struct Post {
        std::vector<PostEffect> effects{};

        // The name of the tone mapping that takes the light of the view, which knows no top, to the colors of the screen, one that `Renderer3D::addToneMapping` added. The renderer offers `agx`, the curve of AgX, which rolls bright light off toward white and keeps the hues of dim light, `aces`, the filmic curve of ACES, which gives more contrast and warmer highlights, `reinhard`, the extended curve of Reinhard, which compresses each channel so the white point reaches white, `cineon`, the filmic curve of Cineon, with deep shadows and soft highlights, `neutral`, which keeps the colors of base colors under a light of 1 and compresses only what lies above, and `none`, which keeps exact colors, as an unlit view that must match the colors of an app does, and clips the light at 1 unless the view writes linear colors.
        std::string toneMapping = "agx";

        // Four numbers that the tone mapping of the view reads as it likes, such as the settings of a curve of an app.
        math::Vec4 toneSettings{};
        AgxLook agxLook = AgxLook::Base;

        // The light that the curve of Reinhard takes to white, as a factor of the white of the screen.
        float whitePoint = 4.0F;

        Grading grading{};

        friend bool operator==(const Post&, const Post&) = default;
    };

    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    Projection projection = Projection::Perspective;

    // The angle the view spans along the axis of `fovAxis`, in radians.
    float fieldOfView = math::Math::kPi / 3.0F;
    FovAxis fovAxis = FovAxis::Vertical;

    // The meters an orthographic view spans along the axis of `fovAxis`.
    float orthographicSize = 10.0F;
    Edges edges{};

    // The distances in meters from the camera of the nearest and farthest things it draws. A perspective may take a far plane at infinity, unless it uses logarithmic depth.
    float nearPlane = 0.1F;
    float farPlane = 1000.0F;

    // Whether the depth of the view grows with the logarithm of the distance from the near plane to the far plane, which keeps surfaces apart by the same share of their distance at every distance up to a finite far plane, for a view that spans a huge range, such as a planet seen from orbit, on a graphics API whose clip space runs from -1 to 1. Surfaces then write their own depth, which turns off the early depth test of the GPU, while the reversed depth of floats that clip space from 0 to 1 takes already keeps far surfaces apart. An orthographic projection keeps its depth, which already runs evenly along the distance.
    bool logarithmicDepth = false;

    // The physical camera whose lens gives the field of view of a perspective and whose settings give the exposure, in place of `fieldOfView` and `exposure`.
    std::optional<Physical> physical{};

    // The factor that light takes on its way to the screen when no physical camera gives one.
    float exposure = 1.0F;

    std::optional<AutoExposure> autoExposure{};

    // A plane of the world that replaces the near plane, so nothing in front of the camera and behind the plane draws, such as the world behind a mirror or a portal. The plane faces away from the camera, which lies behind it.
    std::optional<math::Plane> obliquePlane{};

    // The part of the destination the view covers, and the part outside which it draws nothing, from (0, 0) at the top-left to (1, 1) at the bottom-right. Both may reach past the edges of the destination, such as a pane that scrolls half off the screen, whose view keeps the projection of its whole viewport and draws only inside the destination. The scissor is the viewport when it has none.
    math::Rect viewport{0.0F, 0.0F, 1.0F, 1.0F};
    std::optional<math::Rect> scissor{};

    // The layers the camera sees, as bits that the layers of what it draws share.
    std::uint32_t layers = 0xFFFFFFFFU;
    Clear clear = Clear::Color;
    math::Color clearColor = math::Color::black();
    Background background{};

    // Whether the view draws the depth of its opaque surfaces before it lights them, so each pixel lights only the surface in front, which pays where many lit surfaces cover each other on a GPU that shades every surface it draws, and costs a second draw of every opaque surface on a GPU that hides what lies behind by itself, as the GPUs of phones and of Apple do.
    bool depthPrepass = false;

    // How the view draws its blended surfaces. A device that draws or blends no images of half floats draws them sorted, and the log says once why.
    Transparency transparency = Transparency::Sorted;

    // The offset of the view in pixels, right and down, which the antialiasing of the camera adds its own jitter to when it gathers samples over frames.
    math::Vec2 jitter{};

    // The name of the antialiasing that smooths the edges of the view after its samples resolve, one that `Renderer3D::addAntialiasing` added, or empty for none. The renderer offers `temporal`, which gathers the samples of a jitter over the frames, `fxaa`, which smooths the edges that one frame shows, and `smaa`, which rebuilds the lines of the stairs that one frame shows.
    std::string antialiasing{};

    // The count of the cuts of the camera, which `cut` raises. A view whose camera holds another count than in the frame before starts its history over.
    std::uint32_t cuts = 0;

    // The samples of each pixel of the view, 1, 2, 4 or 8, which smooth the edges of its surfaces, or none for the count that the renderer picks for the device, which is 1 under an antialiasing that gathers samples over frames.
    std::optional<int> samples{};

    // The size of the view against its area in pixels, from 0.25 to 4. Above 1 the view draws more pixels than its area and averages them down, which smooths every edge, thin line and shimmering detail as supersampling does, for captures and small screens, and below 1 it draws fewer and stretches them, which saves time on a slow device. The samples, the antialiasing and the effects of the view work in the pixels it draws, so a size that an effect measures in pixels covers less of the view above 1.
    float resolutionScale = 1.0F;

    // The format of the image that the view draws its light into: half floats with alpha, packed floats without alpha at half the memory, so the view covers what lies under it, or 8 bits of sRGB, which keep the light compressed as x / (1 + x) on each channel, so light far above white survives, while translucent surfaces and the edges that the samples of a pixel smooth mix the compressed light and come out darker over bright light than in floats. None takes half floats where the device draws, blends and filters them, and 8 bits elsewhere.
    std::optional<gpu::Device::PixelFormat> colorFormat{};

    // The color space of the colors that the view writes into its destination: colors of sRGB, the colors of Display P3 with its wider primaries and the same curve, for a destination that a screen of Display P3 shows or a file of that space keeps, or linear colors without the curve, for a render target of floats that later passes read as light, which keep the light above 1 that the tone mapping `none` leaves, so the target holds the high dynamic range of the view. Each color comes into the gamut of the space with its hue kept before its curve. The window of an app shows sRGB, so a view onto the screen keeps `Srgb`.
    graphics::Texture::ColorSpace outputColorSpace = graphics::Texture::ColorSpace::Srgb;

    // The screen of a screen projection, which also turns the camera to face it, so its rotation does not count.
    Screen screen{};

    // The eyes of a stereo camera, outside a headset.
    std::optional<Stereo> stereo{};

    // The names of the effects of the screen that the view runs on its surfaces, in order, such as `ambientOcclusion`, each of which a renderer or a plugin added to the 3D renderer.
    std::vector<std::string> effects{};

    Post post{};

    // Starts the history of the views of the camera over in the next frame they draw, as after a cut to another shot, so temporal antialiasing and the effects of the screen take nothing from the frames before.
    void cut() noexcept;

    friend bool operator==(const Camera3D&, const Camera3D&) = default;

    // Turns the camera to look at the point with its up axis as close to `up` as it can. Throws `std::invalid_argument` for a point at the position of the camera or an up axis along the view.
    void lookAt(math::Vec3 target, math::Vec3 up = math::Vec3::up());

    [[nodiscard]] math::Vec3 getForward() const;
    [[nodiscard]] math::Vec3 getRight() const;
    [[nodiscard]] math::Vec3 getUp() const;

    // The placement of the camera in the world, and its inverse, which takes the world into the space of the camera.
    [[nodiscard]] math::Mat4 getWorldMatrix() const;
    [[nodiscard]] math::Mat4 getViewMatrix() const;

    // The turn of the camera: its rotation, or the orientation of its screen for a screen projection. The axes and matrices of a camera with a screen projection throw `std::invalid_argument` as `Screen::check` does.
    [[nodiscard]] math::Quat getOrientation() const;

    // Returns the listener of audio that hears from the camera, at its position and facing where it looks with its up axis, so `audio.setListener` makes the voices of the world sound as the view shows them. It moves at no velocity, which the app gives the listener when the Doppler effect should hear the camera move.
    [[nodiscard]] audio::Listener getAudioListener() const;

    // Returns the angle that a perspective spans from its bottom to its top in a view of the aspect, from its field of view or its physical camera.
    [[nodiscard]] float getVerticalFieldOfView(float aspect) const;

    // Returns the exposure that light takes on its way to the screen, from the physical camera when it has one.
    [[nodiscard]] float getAppliedExposure() const;

    // Returns the projection of a view of the size in pixels, with the range and direction of depth of the graphics API, the oblique plane and the jitter.
    [[nodiscard]] math::Mat4 getProjectionMatrix(math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Return the position of an eye of a stereo camera, the matrix that takes the world into its space and its projection, which shifts the view of each eye so the two meet at the convergence distance, or at the screen of a screen projection. Throw `std::invalid_argument` for a camera without stereo, an orthographic one or a stereo whose fields cannot draw.
    [[nodiscard]] math::Vec3 getEyePosition(Eye eye) const;
    [[nodiscard]] math::Mat4 getEyeViewMatrix(Eye eye) const;
    [[nodiscard]] math::Mat4 getEyeProjectionMatrix(Eye eye, math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Returns the area that the view covers in a destination, in the units of the destination, such as the design units of the screen or the pixels of a render target.
    [[nodiscard]] math::Rect getViewArea(const math::Rect& destination) const;

    // Returns where a point of the world lands in the destination, in its units, with the distance in meters in front of the camera, which is negative behind it.
    [[nodiscard]] math::Vec3 project(math::Vec3 point, const math::Rect& destination) const;

    // Returns the point of the world that lands on a point of the destination, in its units, at the distance in meters in front of the camera.
    [[nodiscard]] math::Vec3 unproject(math::Vec2 point, float depth, const math::Rect& destination) const;

    // Returns the ray that the camera sees through a point of the destination, in its units, from the near plane and without an end, such as what lies under the pointer.
    [[nodiscard]] math::Ray3D getRay(math::Vec2 point, const math::Rect& destination) const;

    // The checks of the fields that the methods use, which throw `std::invalid_argument` with a sentence that names the field.
    static void checkFieldOfView(float value);
    static void checkOrthographicSize(float value);
    static void checkExposure(float value);
    static void checkWhitePoint(float value);

    // Throws `std::invalid_argument` for samples other than 1, 2, 4 or 8.
    static void checkSamples(int value);

    // Throws `std::invalid_argument` for a resolution scale that is not a finite number from 0.25 to 4.
    static void checkResolutionScale(float value);

    // The formats that a view draws its light into: half floats, packed floats and 8 bits of sRGB.
    static constexpr std::array<gpu::Device::PixelFormat, 3> kColorFormats{gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::Rg11B10Float, gpu::Device::PixelFormat::Rgba8Srgb};

    // Throws `std::invalid_argument` for a format other than those of `kColorFormats`.
    static void checkColorFormat(gpu::Device::PixelFormat value);

    // The name of a pixel format as scripts write it, such as `rgba16Float`.
    [[nodiscard]] static std::string_view getColorFormatName(gpu::Device::PixelFormat value) noexcept;

    // Throws `std::invalid_argument` for a camera with logarithmic depth and a projection that is not orthographic whose near plane is not a finite number above 0, whose far plane does not lie past it, or that has an oblique plane, which takes the depth that logarithmic depth replaces.
    void checkLogarithmicDepth() const;

    // Throws `std::invalid_argument` for a camera that clears to an image whose background cannot draw.
    void checkBackground() const;

    // Throws `std::invalid_argument` for a camera with effects and an oblique plane, whose depth does not keep the distance that the effects read from it.
    void checkEffects() const;
    static void checkPart(const math::Rect& value);

  private:
    // Returns the projection of the aspect without the oblique plane and the jitter, with depth from 0 at the near plane to 1 at the far plane, which places points of the view.
    [[nodiscard]] math::Mat4 getPlainProjection(float aspect) const;
    [[nodiscard]] math::Mat4 makeProjection(float aspect, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Returns the projection through the screen from the point of the world, whose edges are the corners of the screen seen from there.
    [[nodiscard]] math::Mat4 makeScreenProjection(math::Vec3 eye, math::Mat4::DepthRange depthRange, bool reversedDepth) const;
    [[nodiscard]] const Stereo& getCheckedStereo() const;
    [[nodiscard]] static math::Mat4 getViewOf(const math::Quat& orientation, math::Vec3 from) noexcept;
    [[nodiscard]] static math::Vec2 toDevice(math::Vec2 point, const math::Rect& area);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Camera3D::Projection> {
    using Value = haylen::graphics3d::Camera3D::Projection;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"perspective", Value::Perspective}, {"orthographic", Value::Orthographic}, {"frustum", Value::Frustum}, {"screen", Value::Screen}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::FovAxis> {
    using Value = haylen::graphics3d::Camera3D::FovAxis;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Eye> {
    using Value = haylen::graphics3d::Camera3D::Eye;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"left", Value::Left}, {"right", Value::Right}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::StereoLayout> {
    using Value = haylen::graphics3d::Camera3D::StereoLayout;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"sideBySide", Value::SideBySide}, {"topAndBottom", Value::TopAndBottom}, {"anaglyph", Value::Anaglyph}, {"parallaxBarrier", Value::ParallaxBarrier}, {"interlacedLines", Value::InterlacedLines}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::AgxLook> {
    using Value = haylen::graphics3d::Camera3D::AgxLook;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"base", Value::Base}, {"punchy", Value::Punchy}, {"golden", Value::Golden}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Clear> {
    using Value = haylen::graphics3d::Camera3D::Clear;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"color", Value::Color}, {"image", Value::Image}, {"depth", Value::Depth}, {"none", Value::None}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Transparency> {
    using Value = haylen::graphics3d::Camera3D::Transparency;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"sorted", Value::Sorted}, {"weighted", Value::Weighted}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::BackgroundFit> {
    using Value = haylen::graphics3d::Camera3D::BackgroundFit;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"stretch", Value::Stretch}, {"cover", Value::Cover}, {"contain", Value::Contain}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
