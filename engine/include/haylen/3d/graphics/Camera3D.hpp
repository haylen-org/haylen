#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/ImageLayout3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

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

    // How a stereo view shows its two eyes on one display: side by side or top and bottom, each eye squeezed into its half, as 3D televisions and video players take them, red and cyan for glasses of those colors, or both eyes at full size in alternate columns of pixels, as a display with a parallax barrier or lenses shows them without glasses, or in alternate rows, as a passive 3D display with polarized glasses does, or side by side behind the two lenses of a phone viewer, each eye bent against its lens.
    enum class StereoLayout : std::uint8_t {
        SideBySide,
        TopAndBottom,
        Anaglyph,
        ParallaxBarrier,
        InterlacedLines,
        Lenses,
    };

    // The axis that keeps the field of view, the orthographic size and the sensor of a physical camera while the aspect changes, with the other axis following the aspect.
    enum class FovAxis : std::uint8_t {
        Vertical,
        Horizontal,
    };

    // What the view holds before it draws: the clear color and the farthest depth, the clear color with the background image over it where no surface lies, the background of the environment of the view where no surface lies, the farthest depth over what the destination holds, or what the view drew last.
    enum class Clear : std::uint8_t {
        Color,
        Image,
        Environment,
        Depth,
        None,
    };

    // How the view draws its blended surfaces that write no depth: sorted from back to front, each over what lies behind it, or weighted, where each one adds its light weighed by its alpha and its distance into images of its own in any order, which a pass then lays over the view, so crossing and interleaved surfaces need no order.
    enum class Transparency : std::uint8_t {
        Sorted,
        Weighted,
    };

    // How a view that draws fewer pixels than its area comes to the size of its area: stretched between its pixels, each pixel kept as a square of one light, as pixel art shows, rebuilt by a filter that runs along the edges it finds and brings the contrast of fine detail back by the `sharpness` of the camera, or gathered over the frames by the antialiasing of the camera, which spreads the samples of a view smaller than its area over the pixels of the area and shows detail that no single frame holds, and then sharpened the same way.
    enum class Upscaling : std::uint8_t {
        Linear,
        Nearest,
        Sharp,
        Temporal,
    };

    // How the background image fills the view: stretched to its size, covering it with its aspect kept and its edges cut, or contained in it with its aspect kept and the clear color in the bars around it.
    enum class BackgroundFit : std::uint8_t {
        Stretch,
        Cover,
        Contain,
    };

    // How the background image lies around the view: a flat image fitted to the view, a panorama around the whole turn of the camera from straight down to straight up, laid out as an equirectangular image whose middle looks along negative z, or a panorama of the half turn in front of the camera, whose sides stand at negative and positive x, with the clear color behind the camera, as a video of 360 or 180 degrees shows.
    enum class BackgroundProjection : std::uint8_t {
        Flat,
        Equirect360,
        Equirect180,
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

    // The two lenses of a viewer that holds a phone in front of the eyes, in meters on the display behind them: the width of the display that the view covers, the distance between the centers of the lenses, how far their centers lie above the middle of the view, how far the display lies behind them, and the widest angle that a lens shows the eye. A lens shows a point at the tangent `r` from its axis at `r * (1 + x * r^2 + y * r^4)`, by the two numbers of the distortion, and bends red and blue by the shares of the aberration more than green, below 0 for less.
    struct Lenses {
        float displayWidth = 0.14F;
        float separation = 0.064F;
        float height = 0.0F;
        float displayDistance = 0.039F;
        float fieldOfView = math::Math::kPi * 100.0F / 180.0F;
        math::Vec2 distortion{0.34F, 0.55F};
        math::Vec2 aberration{};

        // Throws `std::invalid_argument` for a width, a separation or a distance that is not a finite number above 0, a separation as wide as the display, a height that is not finite, an angle outside 0 to half a turn, a distortion that is not of finite numbers of 0 or more, or an aberration that is not of finite numbers above -1.
        void check() const;

        // The tangent of the angle that the eye sees a point of the display at, from the tangent that the point lies at without the lens.
        [[nodiscard]] float distort(float tangent) const noexcept;

        // The half of the display of an eye without the lens and what the eye sees of it through the lens, as angles from the axis of the lens, for a view of an aspect. Throws `std::invalid_argument` for lenses whose centers lie outside the view.
        [[nodiscard]] Edges getDisplayEdges(Eye eye, float aspect) const;
        [[nodiscard]] Edges getEyeEdges(Eye eye, float aspect) const;

        friend bool operator==(const Lenses&, const Lenses&) = default;
    };

    // Two eyes apart by the separation in meters along the right axis of the camera, whose views meet at the convergence distance in meters, where things show at the same place for both eyes, laid out on the display by the layout. A screen projection meets at its screen. The left eye takes the left or upper half, the red, and the first column or row from the left or the top of the display, and swapping the eyes gives them to the right eye, for a display or glasses that take them the other way around. The layout `Lenses` sees through the lenses, whose angles take the place of the projection of the camera and whose eyes look straight ahead without a convergence.
    struct Stereo {
        float eyeSeparation = 0.064F;
        float convergence = 2.0F;
        StereoLayout layout = StereoLayout::SideBySide;
        bool swapEyes = false;
        Lenses lenses{};

        // Throws `std::invalid_argument` for a separation or a convergence that is not a finite number above 0, or lenses that `Lenses::check` refuses.
        void check() const;

        friend bool operator==(const Stereo&, const Stereo&) = default;
    };

    // The image that a view whose camera clears to an image shows behind its surfaces, as light of its colors times the intensity, which the exposure and the tone mapping of the view take as they take the light of an unlit surface. The image may be any texture, such as the texture of a video, of a render target or of the stream of a plugin, which the view reads in every frame it draws, so a panorama of a video plays around the camera.
    struct Background {
        graphics::Texture image{};
        BackgroundFit fit = BackgroundFit::Cover;
        float intensity = 1.0F;

        // How the image lies around the view, and how it gives each eye its half, which a view of two eyes reads for each eye. A panorama looks along the direction of each pixel, so it turns with the camera and takes no fit.
        BackgroundProjection projection = BackgroundProjection::Flat;
        ImageLayout3D layout = ImageLayout3D::Mono;

        // The turn of a panorama around the up axis in radians, counter-clockwise seen from above.
        float rotation = 0.0F;

        // The texture transform that takes the texture coordinates of the fitted image, or of the panorama, from 0 at its top left to 1 at its bottom right, to those that the image is read at: a 2D affine transform whose last row is 0, 0, 1, such as the turn and the crop of the image of the camera of a phone. The coordinates of a stereo layout run over the image of one eye, whose half the view picks after the transform.
        math::Mat3 transform = math::Mat3::identity();

        // The distances in meters along the view of what the image shows, a flat texture whose first channel the view reads at the texture coordinates of the view, from 0 at its top left to 1 at its bottom right, through the depth transform, a 2D affine transform, with 0 where nothing was measured, such as the depth of the room that a runtime of augmented reality measures. The view writes them into its depth before its surfaces draw, whatever it clears to, so the surfaces behind what the image shows hide behind it.
        graphics::Texture depth{};
        math::Mat3 depthTransform = math::Mat3::identity();

        // Throws `std::invalid_argument` for an image or a depth that is no flat texture, an intensity or a rotation that is not a finite number, an intensity below 0, a transform that is no 2D affine transform of finite numbers or a panorama with a depth, which only a flat image of the view takes.
        void check() const;

        // Whether the transform is a 2D affine transform of finite numbers, whose last row is 0, 0, 1.
        [[nodiscard]] static bool isAffine(const math::Mat3& value) noexcept;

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

    // The eye that a camera without stereo sees for, which picks the half of a stereo image of its background and of the materials it draws, such as the camera of the right eye of a headset. A stereo camera gives each of its views the eye that the view shows.
    Eye stereoEye = Eye::Left;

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

    // A plane of the world that replaces the near plane, so nothing in front of the camera and behind the plane draws, such as the world behind a mirror or a portal. The plane faces away from the camera, which lies behind it. A view that ends before the plane shows only its background.
    std::optional<math::Plane3D> obliquePlane{};

    // The part of the destination the view covers, and the part outside which it draws nothing, from (0, 0) at the top-left to (1, 1) at the bottom-right. Both may reach past the edges of the destination, such as a pane that scrolls half off the screen, whose view keeps the projection of its whole viewport and draws only inside the destination. The scissor is the viewport when it has none.
    math::Rect2D viewport{0.0F, 0.0F, 1.0F, 1.0F};
    std::optional<math::Rect2D> scissor{};

    // The layers the camera sees, as bits that the layers of what it draws share.
    std::uint32_t layers = 0xFFFFFFFFU;
    Clear clear = Clear::Color;
    math::Color clearColor = math::Color::black();
    Background background{};

    // The environment of the view, which takes the place of the environment of its world for the light, the reflections and the background of what it draws, such as a studio around a product that one camera shows apart from the sky of the scene.
    std::optional<lighting3d::Environment3D> environment{};

    // The planes in the world, at most `ClipPlanes3D::kMaxPlanes` with those of the material of a surface, that cut every surface of the view, and whether a point leaves behind any of them or behind all of them. They cut what the camera sees alone, so the shadows of the world, its other views and the splats stay whole. The views of a group camera take those of the group.
    std::vector<math::Plane3D> clipPlanes{};
    ClipPlanes3D::Mode clipMode = ClipPlanes3D::Mode::Union;

    // The fog of the view, which takes the place of the fog of its world, such as the murk of a camera that dives under water. A fog whose largest opacity is 0 keeps the view clear in a world with a fog.
    std::optional<lighting3d::Fog3D> fog{};

    // Whether the view skips what its occluders hide: the instances behind the occluders of its world and, on a device that culls on the GPU, the copies of large batches and runs behind the large opaque surfaces that the view draws. The image is the same either way, and a camera whose view hides little, such as one that looks straight down on a field, saves the work of the test without it.
    bool occlusionCulling = true;

    // The seconds in which an instance goes from one level of detail of its mesh to another, while the view draws both and each leaves out the points that the other draws, so no level pops in, or 0 to change it at once.
    float lodFadeDuration = 0.25F;

    // Whether the view draws the depth of its opaque surfaces before it lights them, so each pixel lights only the surface in front, which pays where many lit surfaces cover each other on a GPU that shades every surface it draws, and costs a second draw of every opaque surface on a GPU that hides what lies behind by itself, as the GPUs of phones and of Apple do.
    bool depthPrepass = false;

    // How the view draws its blended surfaces. A device that draws or blends no images of half floats draws them sorted, and the log says once why.
    Transparency transparency = Transparency::Sorted;

    // What the view shows in place of the light of its surfaces, or none to show the debug view that `Renderer3D::setDebugView` gives every camera.
    DebugView3D debugView = DebugView3D::None;

    // The offset of the view in pixels, right and down, which the antialiasing of the camera adds its own jitter to when it gathers samples over frames.
    math::Vec2 jitter{};

    // The name of the antialiasing that smooths the edges of the view after its samples resolve, one that `Renderer3D::addAntialiasing` added, or empty for none. The renderer offers `temporal`, which gathers the samples of a jitter over the frames, `fxaa`, which smooths the edges that one frame shows, and `smaa`, which rebuilds the lines of the stairs that one frame shows.
    std::string antialiasing{};

    // The count of the cuts of the camera, which `cut` raises. A view whose camera holds another count than in the frame before starts its history over.
    std::uint32_t cuts = 0;

    // The samples of each pixel of the view, 1, 2, 4 or 8, which smooth the edges of its surfaces, or none for the count of the quality of the renderer, which a camera without a count follows when the quality changes. A quality that leaves the count to the device draws 4 where the device does, and 1 under an antialiasing that gathers samples over frames. A view draws the most samples up to the count that the device draws in its format.
    std::optional<int> samples{};

    // The size of the view against its area in pixels, from 0.25 to 4. Above 1 the view draws more pixels than its area and averages them down, which smooths every edge, thin line and shimmering detail as supersampling does, for captures and small screens, and below 1 it draws fewer and stretches them, which saves time on a slow device. The samples, the antialiasing and the effects of the view work in the pixels it draws, so a size that an effect measures in pixels covers less of the view above 1.
    float resolutionScale = 1.0F;

    // The height in pixels that the view draws whatever the size of its area, which takes the place of the resolution scale and gives the width the same scale, such as 180 for the large pixels of pixel art, or none for the resolution scale.
    std::optional<int> renderHeight{};

    // Whether the view draws at the scale that the adaptive quality picks on top of its resolution scale, or none for the views on the screen alone, so the views of render targets, such as mirrors, and of XR sessions follow it only when their camera says so. A view with a render height and a capture never follow it.
    std::optional<bool> dynamicResolution{};

    // How a view below the size of its area comes to that size. A view above it averages its pixels down whatever the upscaling. The upscaling `Temporal` needs an antialiasing that upscales, such as `temporal`, and stretches the view where the device cannot run it.
    Upscaling upscaling = Upscaling::Linear;

    // How much contrast of fine detail the upscalings `Sharp` and `Temporal` bring back at the size of the area, from 0 for none to 1, also in a view that draws at that size, so a scale that changes while the app runs keeps its look.
    float sharpness = 0.5F;

    // Whether the opaque lit surfaces of the view shade once for two or four pixels in the tiles where nobody sees it, which the light of the frame before and the motion of the surfaces tell, while their edges and their depth keep every pixel. A device that shades no tiles at rates of their own shades every pixel, and the log says once why, as do captures and the views of two eyes that draw in one pass.
    bool variableRateShading = false;

    // The largest share of the light between two neighbors that one shading over both may lose under the variable rate shading, from 0 for tiles of one color alone to 1. A higher contrast saves more time and shows softer textures.
    float shadingRateContrast = 0.05F;

    // How the view follows paths of light through its world in place of drawing its surfaces, or none to draw them. The view shows its surfaces until every pixel holds a path, and again whenever the camera or the world changes. It keeps its whole resolution scale under an adaptive quality, and a device that cannot trace draws the surfaces, for the reason that the log says once.
    std::optional<PathTracing3D> pathTracing{};

    // The format of the image that the view draws its light into: half floats with alpha, packed floats without alpha at half the memory, so the view covers what lies under it, or 8 bits of sRGB, which keep the light compressed as x / (1 + x) on each channel, so light far above white survives, while translucent surfaces and the edges that the samples of a pixel smooth mix the compressed light and come out darker over bright light than in floats. None takes half floats where the device draws, blends and filters them, and 8 bits elsewhere.
    std::optional<gpu::Device::PixelFormat> colorFormat{};

    // The color space of the colors that the view writes into its destination: colors of sRGB, the colors of Display P3 with its wider primaries and the same curve, for a destination that a screen of Display P3 shows or a file of that space keeps, or linear colors without the curve, for a render target of floats that later passes read as light, which keep the light above 1 that the tone mapping `none` leaves, so the target holds the high dynamic range of the view. Each color comes into the gamut of the space with its hue kept before its curve. The window and the 2D canvases over it hold the colors of sRGB, so a view onto the screen keeps `Srgb`, which the renderer fits into the gamut of Display P3 instead on a window of Display P3.
    graphics::Texture::ColorSpace outputColorSpace = graphics::Texture::ColorSpace::Srgb;

    // The screen of a screen projection, which also turns the camera to face it, so its rotation does not count.
    Screen screen{};

    // The eyes of a stereo camera, outside a headset.
    std::optional<Stereo> stereo{};

    // The names of the effects of the screen that the view runs on its surfaces, in order, such as `ambientOcclusion`, each of which a renderer or a plugin added to the 3D renderer.
    std::vector<std::string> effects{};

    Post post{};

    // The numbers that the views of the camera give the blocks `view_<collection>` of the shaders of surfaces and post materials, such as the point that walls open around so the camera sees the player behind them.
    Parameters3D parameters{};

    static void describe(core::TypeBuilder<Camera3D>& type);

    // Starts the history of the views of the camera over in the next frame they draw, as after a cut to another shot, so temporal antialiasing and the effects of the screen take nothing from the frames before.
    void cut() noexcept;

    friend bool operator==(const Camera3D&, const Camera3D&) = default;

    // Turns the camera to look at the point with its up axis as close to `up` as it can. Throws `std::invalid_argument` for a point at the position of the camera or an up axis along the view.
    void lookAt(math::Vec3 target, math::Vec3 up = math::Vec3::up());

    // Moves the position, the oblique plane, the clip planes and the screen of a screen projection to an origin moved by the offset, so the camera shows what it showed, such as in a listener of `nodes3d::NodeTree3D::originShifted` that keeps a camera of its own.
    void shiftOrigin(const math::DVec3& offset) noexcept;

    [[nodiscard]] math::Vec3 getForward() const;
    [[nodiscard]] math::Vec3 getRight() const;
    [[nodiscard]] math::Vec3 getUp() const;

    // The placement of the camera in the world, and its inverse, which takes the world into the space of the camera.
    [[nodiscard]] math::Mat4 getWorldMatrix() const;
    [[nodiscard]] math::Mat4 getViewMatrix() const;

    // The turn of the camera: its rotation at a length of 1, or the orientation of its screen for a screen projection. The axes and matrices of a camera throw `std::invalid_argument` for a position that is not finite and for a rotation that is not finite or of length 0, and those of a screen projection as `Screen::check` does.
    [[nodiscard]] math::Quat getOrientation() const;

    // Returns the listener of audio that hears from the camera, at its position and facing where it looks with its up axis, so `audio.setListener` makes the voices of the world sound as the view shows them. It moves at no velocity, which the app gives the listener when the Doppler effect should hear the camera move.
    [[nodiscard]] audio::Listener getAudioListener() const;

    // Returns the angle that a perspective spans from its bottom to its top in a view of the aspect, from its field of view or its physical camera.
    [[nodiscard]] float getVerticalFieldOfView(float aspect) const;

    // Returns the exposure that light takes on its way to the screen, from the physical camera when it has one.
    [[nodiscard]] float getAppliedExposure() const;

    // Returns the projection of a view of the size in pixels, with the range and direction of depth of the graphics API, the oblique plane and the jitter. Throws `std::invalid_argument` for an oblique plane that the camera does not lie behind or that the view ends before.
    [[nodiscard]] math::Mat4 getProjectionMatrix(math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Return the position of an eye of a stereo camera, the matrix that takes the world into its space and its projection, which shifts the view of each eye so the two meet at the convergence distance, or at the screen of a screen projection. Throw `std::invalid_argument` for a camera without stereo, an orthographic one or a stereo whose fields cannot draw.
    [[nodiscard]] math::Vec3 getEyePosition(Eye eye) const;
    [[nodiscard]] math::Mat4 getEyeViewMatrix(Eye eye) const;
    [[nodiscard]] math::Mat4 getEyeProjectionMatrix(Eye eye, math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Returns the area that the view covers in a destination, in the units of the destination, such as the design units of the screen or the pixels of a render target.
    [[nodiscard]] math::Rect2D getViewArea(const math::Rect2D& destination) const;

    // Returns where a point of the world lands in the destination, in its units, with the distance in meters in front of the camera, which is negative behind it. A point level with a camera that is not orthographic, at a distance of 0, lands at no finite place.
    [[nodiscard]] math::Vec3 project(math::Vec3 point, const math::Rect2D& destination) const;

    // Returns the point of the world that lands on a point of the destination, in its units, at the distance in meters in front of the camera.
    [[nodiscard]] math::Vec3 unproject(math::Vec2 point, float depth, const math::Rect2D& destination) const;

    // Returns the ray that the camera sees through a point of the destination, in its units, from the near plane and without an end, such as what lies under the pointer.
    [[nodiscard]] math::Ray3D getRay(math::Vec2 point, const math::Rect2D& destination) const;

    // Returns the space that the camera sees through a rectangle of the destination, in its units, such as the one that a person drags around what to select. Throws `std::invalid_argument` for a rectangle that is not finite or has no area.
    [[nodiscard]] math::Frustum3D getFrustum(const math::Rect2D& part, const math::Rect2D& destination) const;

    // The checks of the fields that the methods use, which throw `std::invalid_argument` with a sentence that names the field.
    static void checkFieldOfView(float value);
    static void checkOrthographicSize(float value);
    static void checkExposure(float value);
    static void checkWhitePoint(float value);

    // Throws `std::invalid_argument` for samples other than 1, 2, 4 or 8.
    static void checkSamples(int value);

    // Throws `std::invalid_argument` for a resolution scale that is not a finite number from 0.25 to 4.
    static void checkResolutionScale(float value);

    // Throws `std::invalid_argument` for a height below 1.
    static void checkRenderHeight(int value);

    // Throws `std::invalid_argument` for a sharpness that is not a number from 0 to 1.
    static void checkSharpness(float value);

    // Throws `std::invalid_argument` for a contrast that is not a number from 0 to 1.
    static void checkShadingRateContrast(float value);

    // Throws `std::invalid_argument` for a resolution scale, a render height, a sharpness or a contrast of the shading rates that cannot draw.
    void checkScale() const;

    // Throws `std::invalid_argument` for planes that `ClipPlanes3D::check` refuses.
    static void checkClipPlanes(const std::vector<math::Plane3D>& value);

    // Throws `std::invalid_argument` for a duration that is not a finite number of 0 or more.
    static void checkLodFadeDuration(float value);

    // The formats that a view draws its light into: half floats, packed floats and 8 bits of sRGB.
    static constexpr std::array<gpu::Device::PixelFormat, 3> kColorFormats{gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::Rg11B10Float, gpu::Device::PixelFormat::Rgba8Srgb};

    // Throws `std::invalid_argument` for a format other than those of `kColorFormats`.
    static void checkColorFormat(gpu::Device::PixelFormat value);

    // Throws `std::invalid_argument` for a camera with logarithmic depth and a projection that is not orthographic whose near plane is not a finite number above 0, whose far plane does not lie past it, or that has an oblique plane, which takes the depth that logarithmic depth replaces.
    void checkLogarithmicDepth() const;

    // Throws `std::invalid_argument` for a camera that clears to an image whose background cannot draw.
    void checkBackground() const;

    // Throws `std::invalid_argument` for a camera with effects and an oblique plane, whose depth does not keep the distance that the effects read from it.
    void checkEffects() const;
    static void checkPart(const math::Rect2D& value);

  private:
    // Returns the projection of the aspect without the oblique plane and the jitter, with depth from 0 at the near plane to 1 at the far plane, which places points of the view.
    [[nodiscard]] math::Mat4 getPlainProjection(float aspect) const;
    [[nodiscard]] math::Mat4 makeProjection(float aspect, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Returns the projection through the screen from the point of the world, whose edges are the corners of the screen seen from there.
    [[nodiscard]] math::Mat4 makeScreenProjection(math::Vec3 eye, math::Mat4::DepthRange depthRange, bool reversedDepth) const;
    [[nodiscard]] const Stereo& getCheckedStereo() const;

    // Throws `std::invalid_argument` for a position that is not finite.
    void checkPosition() const;
    [[nodiscard]] static math::Mat4 getViewOf(const math::Quat& orientation, math::Vec3 from) noexcept;
    [[nodiscard]] static math::Vec2 toDevice(math::Vec2 point, const math::Rect2D& area);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Camera3D::Projection> : EnumTable<haylen::graphics3d::Camera3D::Projection> {
    static constexpr std::array<Entry, 4> kNames{{{"perspective", Value::Perspective}, {"orthographic", Value::Orthographic}, {"frustum", Value::Frustum}, {"screen", Value::Screen}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::FovAxis> : EnumTable<haylen::graphics3d::Camera3D::FovAxis> {
    static constexpr std::array<Entry, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Eye> : EnumTable<haylen::graphics3d::Camera3D::Eye> {
    static constexpr std::array<Entry, 2> kNames{{{"left", Value::Left}, {"right", Value::Right}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::StereoLayout> : EnumTable<haylen::graphics3d::Camera3D::StereoLayout> {
    static constexpr std::array<Entry, 6> kNames{{{"sideBySide", Value::SideBySide}, {"topAndBottom", Value::TopAndBottom}, {"anaglyph", Value::Anaglyph}, {"parallaxBarrier", Value::ParallaxBarrier}, {"interlacedLines", Value::InterlacedLines}, {"lenses", Value::Lenses}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::BackgroundProjection> : EnumTable<haylen::graphics3d::Camera3D::BackgroundProjection> {
    static constexpr std::array<Entry, 3> kNames{{{"flat", Value::Flat}, {"equirect360", Value::Equirect360}, {"equirect180", Value::Equirect180}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::AgxLook> : EnumTable<haylen::graphics3d::Camera3D::AgxLook> {
    static constexpr std::array<Entry, 3> kNames{{{"base", Value::Base}, {"punchy", Value::Punchy}, {"golden", Value::Golden}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Clear> : EnumTable<haylen::graphics3d::Camera3D::Clear> {
    static constexpr std::array<Entry, 5> kNames{{{"color", Value::Color}, {"image", Value::Image}, {"environment", Value::Environment}, {"depth", Value::Depth}, {"none", Value::None}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Transparency> : EnumTable<haylen::graphics3d::Camera3D::Transparency> {
    static constexpr std::array<Entry, 2> kNames{{{"sorted", Value::Sorted}, {"weighted", Value::Weighted}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Upscaling> : EnumTable<haylen::graphics3d::Camera3D::Upscaling> {
    static constexpr std::array<Entry, 4> kNames{{{"linear", Value::Linear}, {"nearest", Value::Nearest}, {"sharp", Value::Sharp}, {"temporal", Value::Temporal}}};
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::BackgroundFit> : EnumTable<haylen::graphics3d::Camera3D::BackgroundFit> {
    static constexpr std::array<Entry, 3> kNames{{{"stretch", Value::Stretch}, {"cover", Value::Cover}, {"contain", Value::Contain}}};
};

} // namespace haylen::core
