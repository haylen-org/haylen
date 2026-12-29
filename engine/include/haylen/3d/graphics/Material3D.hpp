#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/ImageLayout3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Shared handle to how a surface of a mesh draws: its base color, multiplied by its base color texture and the colors of the vertices, how light reflects from it, the light it gives off, and how its alpha draws, which also picks the queue it draws in, unless it draws over everything in the overlay queue. A material with a surface shader of its own draws through it in place of the standard surface, with the values of its uniforms and textures. Every handle sees the changes of the others from the next frame.
class Material3D final {
  public:
    // How light reaches the surface. A lit surface reflects the lights of its world by the metallic and roughness model of glTF, and an unlit one shows its color as it is, whatever lights its world holds. The models of Lambert, a matte surface, and of Blinn and Phong, which adds a highlight, cost a fraction of the lit one, for old phones and far or small things, and take the same options, so a material turns cheap by its model alone. A toon surface steps the light into flat bands or into the shades of its ramp with a hard highlight, and a hair surface shows the two shifted highlights of its strands. A surface that shows only shadows lets everything behind it through but darkens where a shadow falls on it, as the invisible floor under the objects of an augmented reality does. The rest show a value in place of the lights: the normal in the world, the distance along the camera, the distance from the camera, and a matcap, the picture of a lit ball that the camera sees from any side.
    enum class Model : std::uint8_t {
        Lit,
        Unlit,
        Lambert,
        BlinnPhong,
        Toon,
        Hair,
        ShadowOnly,
        Normal,
        Depth,
        Distance,
        Matcap,
    };

    // The sky of the environment that an unlit surface or one of the cheap lit models shows, which reflect nothing by themselves: none, the sky along the reflection of the view, as on polished metal, or along the view bent into the surface by its index of refraction, as through a glass ball.
    enum class EnvironmentMapping : std::uint8_t {
        None,
        Reflection,
        Refraction,
    };

    // How the sky of the environment mapping joins the color of the surface: multiplied with it, as a tinted mirror shows it, mixed with it by its strength, or added to it, as a varnish shows it.
    enum class EnvironmentBlend : std::uint8_t {
        Multiply,
        Mix,
        Add,
    };

    // An opaque surface ignores its alpha, a masked one draws only where its alpha reaches the cutoff, as leaves and fences do, with the edges of its cut turned into the share of the samples of each pixel that it covers in a view with several samples, a hashed one draws each point where its alpha passes a threshold of noise that stays on the surface, so the share of the points it covers follows its alpha, as hair and fading leaves do, and a blended one draws over what lies behind it, sorted from back to front.
    enum class AlphaMode : std::uint8_t {
        Opaque,
        Mask,
        Hashed,
        Blend,
    };

    // Whether a surface writes its depth: by its alpha mode, where every surface does but a blended one, always, never, or for a blended surface first in a pass of depth of its own, so its color draws only on its nearest layer, as a solid object that fades does.
    enum class DepthWrite : std::uint8_t {
        Auto,
        Always,
        Never,
        Prepass,
    };

    // How the light bends through the volume of a transmissive surface: a thin wall lets the light behind it through straight, as a window, a bubble or a leaf does, a sphere bends it in and again out of a round body as wide as its thickness, so the view behind turns over, as a glass ball, a drop or a lens does, and a planar slab bends it into a flat body as deep as its thickness and out again parallel, so the view behind shifts, as a pane of thick glass, an ice block or the surface of water does.
    enum class Refraction : std::uint8_t {
        Thin,
        Sphere,
        Planar,
    };

    // How a blended surface lays its light over what lies behind it: over it by its alpha, as glass and smoke do, added to it, as fire, sparks and light do, taken away from it, as a shadow of ink does, multiplied with it, as a stain or a tinted film does, or added to what its alpha leaves of it, for a surface whose light is already multiplied by its own alpha, so its highlights stay whole as it fades, as clear glass does. The mode `Custom` blends by the blend equation of the material.
    enum class Blend : std::uint8_t {
        Normal,
        Additive,
        Subtractive,
        Multiply,
        Premultiplied,
        Custom,
    };

    // Which depth that a view holds lets a point of the surface draw: one farther than the point, the default, which keeps what lies in front, one farther or as far, one exactly as far, one nearer, one nearer or as far, one that differs, any depth or none. The renderer turns each test into the compare of the depth of its device, whichever way that depth runs.
    enum class DepthTest : std::uint8_t {
        Nearer,
        NearerOrEqual,
        Equal,
        Farther,
        FartherOrEqual,
        NotEqual,
        Always,
        Never,
    };

    // The factors and the operations that blend a point of a surface of the mode `Custom` with what lies behind it: the light of the point times its source factor, combined by the operation with what lies behind it times its destination factor, and the same for the alpha. The light that the surface gives the blend is already multiplied by its alpha.
    struct BlendEquation {
        gpu::Device::BlendOperation colorOperation = gpu::Device::BlendOperation::Add;
        gpu::Device::BlendFactor sourceColor = gpu::Device::BlendFactor::One;
        gpu::Device::BlendFactor destinationColor = gpu::Device::BlendFactor::OneMinusSourceAlpha;
        gpu::Device::BlendOperation alphaOperation = gpu::Device::BlendOperation::Add;
        gpu::Device::BlendFactor sourceAlpha = gpu::Device::BlendFactor::One;
        gpu::Device::BlendFactor destinationAlpha = gpu::Device::BlendFactor::OneMinusSourceAlpha;

        friend bool operator==(const BlendEquation&, const BlendEquation&) = default;
    };

    // The channels of the image of a view that the surface writes, so a surface that writes none still writes its depth and hides what lies behind it, as an invisible wall that keeps a portal clear or the water out of a boat does.
    struct ColorWrite {
        bool red = true;
        bool green = true;
        bool blue = true;
        bool alpha = true;

        friend bool operator==(const ColorWrite&, const ColorWrite&) = default;
    };

    // What closes the cut that clip planes make through a body: nothing, so it stays open, the material of the body itself, or another material.
    struct ClipCap {
        bool closes = false;

        // The material of the cap, or none for the material that holds the cap.
        std::shared_ptr<const Material3D> material{};

        [[nodiscard]] static ClipCap of(const Material3D& material);

        // Two caps are equal when their materials are one, whatever holds them.
        [[nodiscard]] bool operator==(const ClipCap& other) const noexcept;
    };

    // The stencil of a surface: a whole number from 0 to 255 that each pixel of a view holds beside its depth, 0 as the view begins, which surfaces compare with their reference before they draw and change as they do. The compare reads the reference on its left, so `Less` draws where the reference is less than the number of the pixel, and both sides take the read mask first. The operations say what becomes of the number where the compare fails, where it passes and the test of depth fails, and where the point draws, through the bits of the write mask. The back faces of a surface that draws both sides take a face of their own, or that of the front without one.
    struct Stencil {
        gpu::Device::StencilFace front{};
        std::optional<gpu::Device::StencilFace> back{};
        std::uint8_t reference = 0;
        std::uint8_t readMask = 0xFF;
        std::uint8_t writeMask = 0xFF;

        friend bool operator==(const Stencil&, const Stencil&) = default;
    };

    // The faces of the surface that cast the shadows of the lights: the faces it draws, the front faces alone, the back faces alone or both, so a mesh closed on every side can cast from its back faces and keep its lit faces from shadowing themselves, and a plane that the light sees from behind, such as a roof, still casts.
    enum class ShadowFaces : std::uint8_t {
        Auto,
        Front,
        Back,
        Both,
    };

    // How the textures of the standard surface read the surface: along the texture coordinates of the mesh, or projected on the three planes that face the axes of the world or of the mesh, blended by how squarely the surface faces each plane, so a texture covers terrain, cliffs and walls without the stretch of their texture coordinates, fixed in the world or moving with the mesh.
    enum class Projection : std::uint8_t {
        Uv,
        World,
        Object,
    };

    // The space of the normals that the normal texture holds: the tangents of the surface, as a texture that repeats or that many meshes share holds them, or the axes of the mesh, as one baked for a whole model holds them, which needs no tangents and shows no seams.
    enum class NormalSpace : std::uint8_t {
        Tangent,
        Object,
    };

    // What the width of a contour counts: meters of the mesh, scaled with its instance, so the line belongs to the drawing and thins as it goes away, or points of the screen, so it keeps one width at every distance.
    enum class ContourUnit : std::uint8_t {
        Meters,
        Points,
    };

    // How a texture reads the texture coordinates of the mesh: the set it reads, 0 for the first and 1 for the second, and the offset, the turn in radians and the scale of those coordinates, which the texture transform of glTF gives as the scale, then the turn, then the offset. A set of coordinates that the mesh lacks fails its draw, since a mesh without second coordinates gives the first ones in their place.
    struct TextureTransform {
        int texCoord = 0;
        math::Vec2 offset{};
        float rotation = 0.0F;
        math::Vec2 scale{1.0F, 1.0F};

        // The two rows that turn texture coordinates by the transform, each the factors of both coordinates and the offset, the second with the set it reads, as the surfaces of the engine take them.
        [[nodiscard]] std::array<std::array<float, 4>, 2> getRows() const noexcept;

        friend bool operator==(const TextureTransform&, const TextureTransform&) = default;
    };

    // The place of one map in the map texture of a material: its layer, or -1 for no map, how it reads the texture coordinates, and how it wraps along each axis.
    struct Map {
        int layer = -1;
        TextureTransform transform{};
        graphics::Texture::Wrap wrapU = graphics::Texture::Wrap::Repeat;
        graphics::Texture::Wrap wrapV = graphics::Texture::Wrap::Repeat;

        friend bool operator==(const Map&, const Map&) = default;
    };

    // The metallic share runs from 0 for a dielectric, such as plastic, wood or skin, whose base color is the color it scatters, to 1 for a metal, whose base color tints its reflections. The roughness runs from 0 for a mirror to 1 for a matte surface. The textures follow glTF, each reading the texture coordinates of the mesh through its transform: the base color and emissive textures hold colors and the others hold linear values, the metallic and roughness texture scales the metallic share by its blue channel and the roughness by its green one, the normal texture tilts the normal of the surface in the space of its tangents, by its scale, the occlusion texture darkens the light that comes from every side by its red channel, as much as its strength says, and the emissive texture multiplies the emissive color. The emissive color is sRGB, and the surface gives off that color times its strength in candela per square meter, whatever lights it.
    struct Options {
        Model model = Model::Lit;
        math::Color baseColor = math::Color::white();
        graphics::Texture baseColorTexture{};
        float metallic = 0.0F;
        float roughness = 0.5F;
        graphics::Texture metallicRoughnessTexture{};
        graphics::Texture normalTexture{};
        float normalScale = 1.0F;
        graphics::Texture occlusionTexture{};
        float occlusionStrength = 1.0F;
        math::Color emissiveColor = math::Color::black();
        graphics::Texture emissiveTexture{};
        float emissiveStrength = 1.0F;
        TextureTransform baseColorTransform{};
        TextureTransform metallicRoughnessTransform{};
        TextureTransform normalTransform{};
        TextureTransform occlusionTransform{};
        TextureTransform emissiveTransform{};

        // How the five textures give the eyes what they see, such as a stereo panorama of a video on the inside of a sphere: each eye reads its half of a texture at the coordinates that the transform of the texture gives, from 0 to 1 over the image of one eye.
        ImageLayout3D imageLayout = ImageLayout3D::Mono;

        // The projection of the five textures, with the repeats of a texture in each meter of the projection and the sharpness of the blend between its planes, from 1 for a soft blend upward, whose coordinates the transform of each texture turns as it turns texture coordinates. Stochastic tiling reads each texture three times, shifted at random over a grid of triangles, so a texture that repeats over a large surface shows no grid. A projection draws on any mesh, and on a mesh without texture coordinates it reads its textures along the projection alone, while stochastic tiling without a projection draws on a mesh with texture coordinates, both through the variants of the feature `materialExtensions`.
        Projection projection = Projection::Uv;
        float projectionScale = 1.0F;
        float projectionSharpness = 4.0F;
        bool stochasticTiling = false;

        // The number of flat bands of light of a toon surface, the share of a band that the edges between them soften over, from 0 for a hard cut to 1, and how far the two highlights of a hair surface shift along its normal, from -1 to 1, one toward the roots of the strands and one toward their tips. The strands run along the tangents of the mesh, turned by the rotation of the anisotropy.
        float toonBands = 3.0F;
        float toonSoftness = 0.05F;
        float hairShift = 0.1F;

        // The picture of the model `Matcap`, a lit ball that fills its texture, whose color each point takes where the ball faces the camera as the point does, times its base color.
        graphics::Texture matcapTexture{};

        // The range in meters of the models `Depth` and `Distance`, white up to its start and black from its end on. A start past the end turns the shades around.
        float rangeStart = 0.0F;
        float rangeEnd = 10.0F;

        // The sky that a surface of the models `Unlit`, `Lambert` and `BlinnPhong` shows, that of its reflection environment or of the environment of its view, sharp at a roughness of 0 and blurred as it grows, how it joins the color and how much of it does, from 0 to 1. A view without an environment leaves the color as it is.
        EnvironmentMapping environmentMapping = EnvironmentMapping::None;
        EnvironmentBlend environmentBlend = EnvironmentBlend::Multiply;
        float environmentStrength = 1.0F;

        // How the alpha covers what lies behind the surface, and the alpha from which a masked surface draws, where a cutoff above 1 hides the whole surface.
        AlphaMode alphaMode = AlphaMode::Opaque;
        float alphaCutoff = 0.5F;
        DepthWrite depthWrite = DepthWrite::Auto;

        // How a blended surface lays its light over what lies behind it, with the equation that the mode `Custom` blends by, which every other mode leaves unread.
        Blend blend = Blend::Normal;
        BlendEquation blendEquation{};

        // The test of depth of the surface in every pass of a view that draws it, its depth prepass and G-buffer among them, and the bias that moves its depth toward the camera, by a constant count of the smallest steps of the depth of the view and by a factor of the slope of the surface, so a surface that lies on another, such as a road on the ground, wins over it without fighting, which the shadows of the lights leave out, since their own biases keep each surface from shadowing itself.
        DepthTest depthTest = DepthTest::Nearer;
        float depthBias = 0.0F;
        float depthBiasSlope = 0.0F;

        // The channels of the image of a view that the surface writes in its views.
        ColorWrite colorWrite{};

        // The stencil that the surface tests and writes in its views, or none for a surface that leaves the stencil alone, so one surface marks the pixels that another draws in or keeps out of, as the glass of a portal, the silhouette of a hero behind a wall or a hole cut into the ground do. The shadows of the lights and the depth that a view draws into a target of its own ignore it.
        std::optional<Stencil> stencil{};

        // The order of the surface among the surfaces of its queue, from `kMinRenderOrder` to `kMaxRenderOrder`, which draw by their order first, from the lowest, and then as their queue sorts them, so a road draws after the ground it lies on, or the glass of a bottle after the liquid inside it.
        int renderOrder = 0;

        // The names that the passes of the views pick the surfaces they draw by, such as `water` or `outlined`.
        std::vector<std::string> tags{};

        // How many times a material whose surface shader draws in shells, such as the fur of the engine, draws its surface in one draw, from the skin outward, which the vertex hook of the shader moves apart, from 1 to `kMaxShells`. More shells give a smoother coat and cost as much as the surface for each one.
        int shells = 1;

        // The contour of the surface, a line of one color, sRGB, around its silhouette and along the edges of its parts that stand before others, as an ink drawing has: the back faces of the mesh draw once more, moved out along its normals by the width, 0 for no contour. The depth of the view hides the line as it hides the surface, no light reaches it and it casts no shadow. The alpha of the colors of the vertices thins the line of an opaque surface, down to none at 0. An opaque, masked or hashed standard surface takes one.
        float contourWidth = 0.0F;
        ContourUnit contourUnit = ContourUnit::Meters;
        math::Color contourColor = math::Color::black();

        // The wireframe of the surface, smooth lines of one color, sRGB with its alpha, along the edges of the triangles that the barycentric coordinates of the mesh name, as wide as the width in points of the screen at every distance, 0 for no lines. The lines lie over the surface, or draw alone from both sides with `wireframeOnly`, which leaves the surface and its shadows out, so what lies behind it shows between them. No light reaches the lines, and they fade with the fade of the surface. A standard surface without a displacement map takes them, on a mesh with the coordinates of `MeshTools3D::addBarycentrics`.
        float wireframeWidth = 0.0F;
        math::Color wireframeColor = math::Color::black();
        bool wireframeOnly = false;

        // Whether a lit surface shows each face with the normal of its plane, as a low polygon model or a cut gem does, whatever normals its mesh holds, and whether the light of the surface takes a noise of one step of the precision of the image of its view, so a smooth gradient, such as a sky dome or a soft glow, shows no bands.
        bool flatShading = false;
        bool dither = false;

        // Whether a blended surface writes its alpha into the reactive mask of the views whose antialiasing reads it, such as an upscaler of a GPU vendor, which then trusts the history of the pixels it covers less, so smoke, sparks and glass that move apart from the surfaces behind them leave no trails. A blended surface that moves with what lies behind it, such as a decal or a film of water on the ground, turns it off.
        bool reactive = true;

        // The distances from the camera in meters over which the standard surface fades out, whole at the start and gone at the end, so a start below the end fades it as it goes away, as far grass does, and a start past the end as it comes near, as a wall between the camera and a character does. Equal distances, the default, keep it whole. A surface that fades takes the alpha mode `Hashed` or `Blend`, which draw the alpha that the fade lowers.
        float fadeStart = 0.0F;
        float fadeEnd = 0.0F;

        // The light that passes through a lit surface, as glass, water and gems let it, by the transmission of glTF: the share of the light behind the surface that passes, from 0 to 1, which takes the place of the light that the surface scatters, tinted by its base color and bent by its index of refraction, which also sets how much a dielectric reflects, the refraction that says the shape of the volume the light crosses, thin by default, and the thickness in meters of that volume, along the scale of its instance, inside which the light takes the attenuation color after the attenuation distance in meters. A thin wall, or a thickness of 0 whatever the refraction, bends and tints nothing, as the thin-walled surfaces of glTF do. The light behind a surface with subsurface scattering crosses at least that thickness. A transmissive surface draws after every opaque and masked surface and the sky, which it shows behind it, blurred by its roughness, and draws in the blended queue whatever its alpha mode. A mask or hashed alpha cuts the surface first, and light passes through the points that stay.
        float transmission = 0.0F;
        float ior = 1.5F;
        Refraction refraction = Refraction::Thin;
        float thickness = 0.0F;
        math::Color attenuationColor = math::Color::white();
        float attenuationDistance = std::numeric_limits<float>::infinity();

        // How far the index of refraction of a transmissive volume spreads over the colors, by the dispersion of glTF, 0 for none, as the Abbe number of the glass gives it: 20 over that number, so a dense flint glass of 30 takes about 0.67 and a diamond about 0.36. The red light bends less and the blue light more, so the view behind the edges of a gem or a prism splits into colors.
        float dispersion = 0.0F;

        // Whether a transmissive volume focuses the light that it lets through into caustics on what lies behind it, as a glass ball, a lens or a bottle of water does, which brightens its tinted shadow where its bent rays meet, by the normals of its mesh. A volume of the refraction `Thin` bends no light and focuses none. The modern tier of the 3D renderer draws them in the shadows of the lights whose filter reads depths, and the portable tier tints the shadows without focusing them.
        bool caustics = false;

        // The layers over the model of a lit surface, by the extensions of glTF, which the standard surface draws through the variants of the feature `materialExtensions` of `graphics3d.features`. The specular layer scales the reflection of a dielectric by its strength from 0 to 1 and tints it by its color, sRGB, at the angle it faces the light. The clear coat lays a clear varnish over the surface, from 0 to 1, with a roughness of its own and the normal of the surface, or of its own normal map tilted by its normal scale, as car paint and lacquered wood have. The sheen gives the fibers of cloth, such as velvet and satin, a glow at grazing angles, of its color, sRGB, which black turns off, and its roughness. The thin film, from 0 to 1, tints the reflection by the colors that a film of its index of refraction and of a thickness in nanometers from its minimum to its maximum shows, as a soap bubble, an oil slick or anodized metal does. The anisotropy, from 0 to 1, stretches the highlight along the tangents of the mesh turned by its rotation in radians, as brushed metal and hair do, and the diffuse transmission, from 0 to 1, lets the light that reaches the back of a thin surface through as a diffuse glow of its color, sRGB, as a leaf, paper or a lampshade does. The transmission scatter, from 0 to 1, turns that share of the transmission into diffuse light of its color, sRGB, which its anisotropy, between -1 and 1 without either end, sends back toward the light at -1, through the surface at 1 and half each way at 0, as frosted glass, paper and a thin sheet of wax do, by the scatter of glTF, which lights a volume as it lights a thin wall. The flakes, from 0 for none to 1, put flecks of metal of their color, sRGB, into the base, each in a cell of a grid that has the density in cells for each unit of the texture coordinates, tilted by up to the tilt of their normals from 0 to 1 and of their roughness, which sparkle near the eye and blend into a metal of their share far away, as metallic paint does.
        float specular = 1.0F;
        math::Color specularColor = math::Color::white();
        float clearcoat = 0.0F;
        float clearcoatRoughness = 0.0F;
        float clearcoatNormalScale = 1.0F;
        math::Color sheenColor = math::Color::black();
        float sheenRoughness = 0.0F;
        float iridescence = 0.0F;
        float iridescenceIor = 1.3F;
        float iridescenceThicknessMinimum = 100.0F;
        float iridescenceThicknessMaximum = 400.0F;
        float anisotropy = 0.0F;
        float anisotropyRotation = 0.0F;
        float diffuseTransmission = 0.0F;
        math::Color diffuseTransmissionColor = math::Color::white();
        float transmissionScatter = 0.0F;
        math::Color transmissionScatterColor = math::Color::white();
        float transmissionScatterAnisotropy = 0.0F;
        float flakes = 0.0F;
        float flakeDensity = 500.0F;
        float flakeTilt = 0.3F;
        float flakeRoughness = 0.2F;
        math::Color flakeColor = math::Color::white();

        // The retroreflection of a lit surface, from 0 for the reflection of a mirror to 1, which sends the reflection of its base back toward where the light comes from, as road signs, safety vests and the eyes of a cat at night do, by the retroreflection of glTF, while the clear coat, the sheen and the light that passes through keep their own reflections.
        float retroreflection = 0.0F;

        // The subsurface scattering of a lit surface that light enters, wanders under and leaves elsewhere, as skin, wax, marble, milk and leaves do, by the subsurface of OpenPBR: its share of the diffuse light from 0 to 1, the color that the light takes under the surface, sRGB, times the base color, the radius in meters that the light wanders before it leaves, scaled for each color by the radius scale, linear, so red light wanders farthest under skin, and the anisotropy of its scattering from -1 for light that turns back to 1 for light that goes on, without either end. The light wraps past the edge between light and shadow by as much as the radius spans of the curve of the surface, and the light behind a thin part, such as an ear or a nostril, shows through by the thickness of the material, or by the distance through the casters in front of the point that the shadows of a light that casts them measure, whichever is larger, as it fades over the radius.
        float subsurface = 0.0F;
        math::Color subsurfaceColor = math::Color::white();
        float subsurfaceRadius = 0.01F;
        math::Color subsurfaceRadiusScale{1.0F, 0.5F, 0.25F, 1.0F};
        float subsurfaceAnisotropy = 0.0F;

        // The relief and the details of the surface, which its maps hold. The height map raises the surface by its red, white the highest, through parallax occlusion, down to the height scale in units of the texture coordinates where the map is black, so the textures and maps that read its set of texture coordinates show the bumps and hollows of the relief while the shape, the depth and the shadows stay those of the mesh. The detail color map brightens or darkens the base color around a middle gray, sRGB, and the detail normal map lays its normals, tilted by the detail normal scale, over the normals of the surface, each repeating at a scale of its own through its transform, as the pores of skin and the grain of wood do.
        float heightScale = 0.05F;
        float detailNormalScale = 1.0F;

        // The normals and the heights of the surface in other forms than a normal texture in the space of the tangents. A normal texture of the space `Object` holds the normals of the mesh along its own axes, which turn with its instance and its skin and read no normal scale and no projection. The bump map tilts the normals by the slopes of its red, black the lowest and white the highest, over the bump scale in meters, so a photograph of a height lights its bumps without a normal texture. The displacement map moves the vertices along their normals by its red, from the displacement bias in meters where it is black to the bias plus the displacement scale where it is white, in every pass, so the outline, the depth and the shadows show the relief that a mesh of enough vertices holds, on a mesh with normals and texture coordinates, through the variants of the feature `materialDisplacement`. The heights of both follow the scale of the instance. A displacement past the bounds of the mesh takes new bounds through `Mesh3D::setBounds`, since the bounds of the mesh decide which views and shadows draw it.
        NormalSpace normalSpace = NormalSpace::Tangent;
        float bumpScale = 0.01F;
        float displacementScale = 0.1F;
        float displacementBias = 0.0F;

        // The light map, which holds the light from every side that reaches a lit surface, baked ahead as RGBM: its color times the fourth power of its alpha times the light map range, linear, as `MeshTools3D::encodeLightmap` writes it, which takes the place of the light of the ambient and hemisphere lights, usually along the second texture coordinates of the mesh, as a scene of baked light reads it. Each instance reads the part of the map that its place in it names, as `Copies3D::kWholeLightMap` describes. The light map reads no smaller levels of its image than its highest level of detail, 0 the full image, so the parts of a map that lie side by side with a margin of a few texels never blend into each other from afar. A bicubic light map blends the sixteen texels around a point by a cubic curve instead of the four nearest by straight lines, which hides the steps of its texels up close and takes four reads of each of its maps. Two maps go with it at the same place: the direction map holds the mean direction that the light comes from, along the texture coordinates of the light map, up them and along the normal of the mesh, from -1 to 1 in its colors, whose length tells how much of the light agrees on it, so the normal and bump maps of the material tilt the baked light, and the shadow mask holds in each of its channels the share of its light that one light with that channel as its `lighting3d::Light3D::shadowMask` keeps past the shadows baked for it.
        float lightMapRange = 8.0F;
        float lightMapMaxLod = 1000.0F;
        bool lightMapBicubic = false;

        // The maps of the material, each a layer of one texture array of the color space `Linear`, so a material binds all of them through one texture. Each map scales its value by the channel that glTF names: the red of the clear coat, the green of its roughness and the colors of its normal map, the colors of the sheen color and the alpha of the sheen roughness, the alpha of the specular strength and the colors of the specular color, the red of the thin film and the green of its thickness, which picks it from the minimum to the maximum, the red and green of the direction of the anisotropy from -1 to 1 with its strength in the blue, and the alpha of the diffuse transmission with the colors of its color, the red of the subsurface with the colors of its color, the red of the alpha map, which scales the alpha, the red of the height map, the colors of the detail color and normal maps, the colors and alpha of the light map, the colors of its direction map, the four channels of the shadow mask, the red of the transmission map, which scales the transmission, the green of the thickness map, which scales the thickness, the red of the retroreflection map, which scales the retroreflection, and the alpha of the transmission scatter with the colors of its color. The maps of colors hold sRGB values, which the surface decodes, so every map of the array keeps its values as they are.
        graphics::Texture mapTexture{};
        Map clearcoatMap{};
        Map clearcoatRoughnessMap{};
        Map clearcoatNormalMap{};
        Map sheenColorMap{};
        Map sheenRoughnessMap{};
        Map specularMap{};
        Map specularColorMap{};
        Map iridescenceMap{};
        Map iridescenceThicknessMap{};
        Map anisotropyMap{};
        Map diffuseTransmissionMap{};
        Map diffuseTransmissionColorMap{};
        Map subsurfaceMap{};
        Map subsurfaceColorMap{};
        Map alphaMap{};
        Map heightMap{};
        Map detailColorMap{};
        Map detailNormalMap{};
        Map lightMap{};
        Map transmissionMap{};
        Map thicknessMap{};
        Map retroreflectionMap{};
        Map bumpMap{};
        Map displacementMap{};
        Map toonRampMap{};
        Map transmissionScatterMap{};
        Map transmissionScatterColorMap{};
        Map lightMapDirection{};
        Map shadowMask{};

        // Whether the back faces draw too, which a surface seen from both sides, such as a leaf, needs. A blended surface of a view that sorts its blended surfaces draws its back faces before its front faces, so its far side shows through its near side.
        bool doubleSided = false;

        // Whether a double-sided blended surface draws both of its faces in one draw, which halves the draws of a surface that never covers itself, such as a flat sheet, a sprite or a ribbon that faces the camera, whose order needs no second draw.
        bool singlePass = false;

        // The faces of the surface that cast shadows, by default those it draws.
        ShadowFaces shadowFaces = ShadowFaces::Auto;

        // The planes in the world, at most `ClipPlanes3D::kMaxPlanes` with those of the camera, that cut the surface, its contour and its wireframe in every pass, so an effect or a pick meets nothing where they cut, and whether a point leaves behind any of them or behind all of them. The shadows stay whole unless `clipShadows` cuts them too, so a model that opens keeps the shadow it stands in. A cut shows the inside of the mesh, which a surface with `doubleSided` draws. A shader of the app takes them through its variants with the feature `mask`.
        std::vector<math::Plane3D> clipPlanes{};
        ClipPlanes3D::Mode clipMode = ClipPlanes3D::Mode::Union;
        bool clipShadows = false;

        // Whether a solid face closes the cut of every clip plane that crosses the surface, those of the camera and of its clip groups too, with this material or another one, which `checkClipCap` has to take. Without a value the cap of the nearest clip group closes a surface that does not keep from writing its depth, and one that closes nothing leaves the surface open in every group, such as a fence, a leaf or a cloth, whose mesh has no inside. The cap fills the inside of the whole mesh of the instance, so the mesh has to be closed, and a mesh of several materials takes the cap of the first one that has it. Its textures repeat once for each meter along the plane.
        std::optional<ClipCap> clipCap{};

        // Whether the surface draws in the overlay queue, after every other surface of its view, sorted from back to front and over whatever lies in front of it, as gizmos, markers and outlines that show through walls do. It still draws as its alpha mode says, and casts no shadow and takes no effect of the screen.
        bool overlay = false;

        // Whether the light of the surface takes the exposure, the grading and the tone mapping of its view. A surface without them draws after every other surface of its view into a layer of its own, which the output of the view lays over the toned image, so an unlit color shows on the screen as it is written, as the labels, screens and markers of an interface in the world need. It still tests and writes the depth of the view, and takes no effect of the screen, no effect of the post chain and no jitter of the antialiasing, so its edges hold still. No fog lies in front of it either.
        bool toneMapped = true;

        // Whether the fog of the view lies in front of the surface, by the way the surface blends: over the light that it hides from what lies behind it, or as less of what a surface that adds, takes away or multiplies does to it. A surface without the tone mapping of its view takes none.
        bool fog = true;

        // The distance in meters over which a blended surface of a surface shader fades where it meets the opaque surfaces behind it, so its edge never cuts through them, as soft particles, smoke and fog do, and 0 for a hard edge. A soft surface makes its view draw a G-buffer, whose depth it reads.
        float softDistance = 0.0F;

        // The environment whose sky the surface reflects, which takes the place of the environment of its view for the reflections of a lit surface, for its environment mapping and for the sky that shows through a transmissive one, while its ambient light stays that of the view, as a car under the studio of its showroom in a scene that the sun lights. A material without one reflects the environment of its view.
        std::optional<lighting3d::Environment3D> reflectionEnvironment{};

        // A shader of the app or a plugin, a `.shader` package compiled from a source that includes `haylen/3d/surface3d.glsl`, a surface shader, which gives each point of the surface its color, alpha, normal and the rest of the model of glTF in place of the standard surface and may move each vertex, or from a source that includes `haylen/3d/raw3d.glsl` and declares the program `raw3d`, a raw shader, which writes its own vertex and fragment stages and draws its color as it is, unlit. Its uniforms and textures take their values through `set` and `setTexture`, while the options keep the model, the alpha mode with its cutoff, the depth write, the faces and the overlay queue. The textures and factors of the standard surface stay unread, and a transmission above 0 draws a surface shader in the transmissive pass, whose share the shader gives.
        graphics::Shader shader{};

        friend bool operator==(const Options&, const Options&) = default;
    };

    // The type of the value of an option.
    template <auto Member> using OptionValue = std::remove_cvref_t<decltype(std::declval<const Options&>().*Member)>;

    // The program that every surface shader holds, with a variant for each pass, mesh and material that `haylen/3d/surface3d.glsl` declares, and the program of every raw shader, whose variants `haylen/3d/raw3d.glsl` declares unless the source declares its own.
    static constexpr std::string_view kSurfaceProgram = "surface3d";

    static constexpr std::string_view kRawProgram = "raw3d";

    // The lowest and highest render order of a surface.
    static constexpr int kMinRenderOrder = -128;
    static constexpr int kMaxRenderOrder = 127;

    // The most shells that a material draws its surface in, and the feature that the variants of a surface shader that draws in shells take.
    static constexpr int kMaxShells = 64;
    static constexpr std::string_view kShellsFeature = "shells";
    static constexpr std::string_view kBarycentricFeature = "barycentric";

    // The feature that the variants of a surface shader that draws its depth alone take, for shadow maps and depth images.
    static constexpr std::string_view kCasterFeature = "caster";

    // Makes a material of the options. Throws `std::invalid_argument` for a shader that is neither a surface shader nor a raw shader or that declares a multisampled texture, a raw shader of a lit material, with a soft distance, flat shading or a dither, a cutoff that is not a finite number of 0 or more, a metallic share, a roughness, an occlusion strength or a transmission outside 0 to 1, an index of refraction below 1, a thickness below 0, an attenuation distance that is not above 0, a transmission above 0 for a model that lets no light through or for a surface without tone mapping, a reflection environment for a surface that shows no sky, a surface that shows only shadows without the alpha mode `Blend`, a matcap without its texture, a model besides `Lit` and `Unlit` or an environment mapping with a shader, a color, a normal scale or an emissive strength that is not finite, an emissive strength below 0, a soft distance that is not a finite number of 0 or more or that a material without a surface shader or with transmission asks for, fade distances that are not finite numbers of 0 or more or that differ for a material with a shader of its own or an alpha mode other than `Hashed` and `Blend`, a texture that is not flat, a metallic and roughness, normal or occlusion texture whose color space is not `Linear`, a strength, roughness or share of a layer or its flakes outside 0 to 1, a dispersion or a thickness of the thin film below 0, an index of refraction of the thin film below 1, a flake density that is not above 0, a subsurface radius that is not above 0, a subsurface or transmission scatter anisotropy that does not lie between -1 and 1, a value of a layer that is not finite, a map texture that is not a texture array of the color space `Linear`, a texture transform whose texture coordinates are neither 0 nor 1 or whose offset, turn or scale is not finite, a depth bias or slope that is not finite, a render order outside `kMinRenderOrder` to `kMaxRenderOrder`, shells outside 1 to `kMaxShells` or more than one for a material whose shader draws none, a blend other than `Normal` for a surface that is not blended, a blend equation that reads the blend color, an empty tag, more than `ClipPlanes3D::kMaxPlanes` clip planes or one whose normal has no length of one, or a map of the material whose layer the map texture lacks or that wraps to a border.
    [[nodiscard]] static Material3D create(const Options& options);
    [[nodiscard]] static Material3D create();

    // Returns a material that shares the state of the material that `owner` holds and keeps `owner` alive for as long as it lives, such as the asset of a `.material3d` file, which the cache of assets keeps while a material of it lives.
    [[nodiscard]] static Material3D share(std::shared_ptr<const Material3D> owner) noexcept;

    Material3D() = default;

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }

    [[nodiscard]] const Options& getOptions() const noexcept;

    // Changes the options, checked as `create` checks them. Options equal to those the material holds change nothing, so a view where the app sets them in every frame holds still.
    void setOptions(const Options& value);

    // Takes the options and the values of the uniforms and textures of another material in one change, which every handle of this one shows from the next frame, as a `.material3d` file that hot reload reads again does, while this material keeps its number.
    void assign(const Material3D& source);

    // Takes the options and the values of another material as `assign` does, with a copy of the material that closes its cuts, so no later change of either reaches this one.
    void assignApart(const Material3D& source);

    // The value of one option, such as `getOption<&Material3D::Options::roughness>()`, and a change of one option that keeps the others, checked as `setOptions` checks them.
    template <auto Member> [[nodiscard]] const OptionValue<Member>& getOption() const noexcept {
        return getOptions().*Member;
    }
    template <auto Member> void setOption(OptionValue<Member> value) {
        Options changed = getOptions();
        changed.*Member = std::move(value);
        setOptions(changed);
    }

    // Describes the options that a person tunes, with their ranges, units, groups and hints, as the type `Material3D` of the type registry, so tools show and edit a material as they do any other object. The textures, the map texture with its maps, the transforms of the textures, the clip planes with their cap, the reflection environment and the shader are what the material holds, which the API sets.
    static void describe(core::TypeBuilder<Material3D>& type);

    // A number that no other material of the process takes, which sorts the draws of one material together.
    [[nodiscard]] std::uint32_t getId() const noexcept;

    // Grows with every change of the options, of a value or of a texture of the surface shader.
    [[nodiscard]] std::uint32_t getVersion() const noexcept;

    // Grows as `getVersion` does, but for a change of what an opaque caster shows only in the light, its color, metalness, roughness, emission and draw order, so a shadow map keeps the shadow of a surface that glows or changes its color.
    [[nodiscard]] std::uint32_t getCasterVersion() const noexcept;

    // Throws `std::invalid_argument` for the options of a material that cannot close a cut. A cap is a flat face among the opaque surfaces, so its material is opaque and tone mapped, writes its depth and has no transmission, overlay, stencil, shells, displacement or other material as a cap of its own.
    static void checkClipCap(const Options& options);

    // The material that closes the cuts through this one, itself or another one, or null for a material that names none.
    [[nodiscard]] const Material3D* findClipCap() const noexcept;

    // Whether the material keeps every cut through the surface open, so its faces belong to no body that the cap of another surface of the mesh closes.
    [[nodiscard]] bool staysOpen() const noexcept;

    // Whether the lights of the world reach a surface of the model.
    [[nodiscard]] static bool isLit(Model model) noexcept;

    // Whether the model is one of the cheap ones, `Lambert` and `BlinnPhong`, which the standard surface draws through the variants of the feature `simpleModels`.
    [[nodiscard]] static bool isSimple(Model model) noexcept;

    // Whether the standard surface shows a value or the sky in place of the lights, through the variants of the feature `displayModels`: the models `Normal`, `Depth`, `Distance` and `Matcap`, and an unlit surface with an environment mapping.
    [[nodiscard]] static bool isDisplay(const Options& options) noexcept;

    // Whether light passes through the surface, which only the models `Lit`, `Toon` and `Hair` let it, so it draws after the opaque and masked surfaces and the sky.
    [[nodiscard]] static bool isTransmissive(const Options& options) noexcept;

    // Whether the material has a texture besides its base color texture, which a lit surface reads.
    [[nodiscard]] bool hasSurfaceTextures() const noexcept;

    // Whether the material has a layer that changes how its surface reflects, retroreflection included, a map texture, flakes, subsurface scattering, a scatter of its transmission, a projection or stochastic tiling, or shades as a toon, as hair or by its shadows alone, so its standard surface draws through the variants of the extensions. The cheap models and the models without lights leave the layers out, so only their maps, their projection and their normals in the space of the mesh ask for those variants.
    [[nodiscard]] bool hasExtensions() const noexcept;

    // Whether the alpha of the standard surface comes through the variants of the extensions, from a map texture, a projection or stochastic tiling, so the passes that read only its alpha, its shadows, its depth and its outlines, read it through them too.
    [[nodiscard]] bool hasExtendedAlpha() const noexcept;

    // Whether the displacement map of the standard surface moves the vertices of its mesh, so every pass draws it through the variants of the displacement.
    [[nodiscard]] bool isDisplaced() const noexcept;

    // The maps of the material in the order of the rows that the standard surface reads them in: the clear coat, its roughness and its normal, the sheen color and roughness, the specular strength and color, the thin film and its thickness, the anisotropy, the diffuse transmission and its color, the subsurface and its color, the alpha, the height, the detail color and normal, the light map, the transmission, the thickness, the retroreflection, the bump, the displacement, the ramp of a toon surface, the transmission scatter and its color, the direction of the light map and the shadow mask.
    [[nodiscard]] static std::array<const Map*, 29> getMaps(const Options& options) noexcept;

    // The transforms of the textures of the material in the order of the rows that the standard surface reads them in: the base color, the metallic and roughness, the normal, the occlusion and the emissive texture.
    [[nodiscard]] static std::array<const TextureTransform*, 5> getTransforms(const Options& options) noexcept;

    // Whether a texture or a map that the material has reads the second texture coordinates.
    [[nodiscard]] static bool readsSecondCoordinates(const Options& options) noexcept;

    [[nodiscard]] bool hasShader() const noexcept;

    // How many shells a draw of the material holds: `shells` for a surface shader whose variants take the feature `shells`, and 0 for every other material, whose surface draws once.
    [[nodiscard]] int getShells() const;

    [[nodiscard]] bool hasContour() const noexcept;

    // A number that grows with every change of the options alone, while `getVersion` also grows with the values of the shader.
    [[nodiscard]] std::uint32_t getOptionsVersion() const noexcept;

    // How often the options or the values of any material changed, or a material ended, since the process started, so what follows materials looks at them again only when one did.
    [[nodiscard]] static std::uint32_t getChanges() noexcept;

    // How often the width or the unit of the contour of any material changed since the process started, so a world measures the lines of its instances again only when one did.
    [[nodiscard]] static std::uint32_t getContourChanges() noexcept;

    // Makes the material that draws the contour with the contour surface of the engine, or takes what changed since into it, which the renderer does on the frame thread before it draws a contour, and returns that material, invalid until then.
    void prepareContour(const graphics::Shader& shader) const;
    [[nodiscard]] const Material3D& getContour() const noexcept;

    [[nodiscard]] bool hasWireframe() const noexcept;

    // Whether the material draws its surface, which one that draws its wireframe alone leaves out with its shadows.
    [[nodiscard]] bool drawsSurface() const noexcept;

    // The material that draws the lines of the wireframe, which follows the options of a material with one, and which the renderer gives the wireframe surface of the engine and what changed since on the frame thread before it draws the lines.
    void prepareWireframe(const graphics::Shader& shader) const;
    [[nodiscard]] const Material3D& getWireframe() const noexcept;

    // Whether the shader of the material takes the feature `barycentric`, whose draws read the barycentric coordinates of their meshes.
    [[nodiscard]] bool readsBarycentrics() const;

    // Whether the surface of the material draws its depth alone, as the standard surface does and a shader whose variants take the feature `caster` does, while another shader, such as the one of a sky, hides nothing from the GPU culling and leaves no depth in a render target.
    [[nodiscard]] bool hasCaster() const;

    // Whether the material draws through a raw shader, which holds the fog of its view in every variant.
    [[nodiscard]] bool hasRawShader() const;

    // Sets a uniform of the surface shader by name: a number fills a `float` or `int`, a vector fills a `vec2` or `vec3`, a color fills a `vec3` with its red, green and blue or a `vec4` with all four, and a matrix fills a `mat4`. Every number of a uniform at once fills an array or a matrix in column order. Throws `std::logic_error` for a material without a shader and `std::invalid_argument` when the shader has no such uniform or the value does not fit its type.
    void set(std::string_view name, float value);
    void set(std::string_view name, math::Vec2 value);
    void set(std::string_view name, math::Vec3 value);
    void set(std::string_view name, math::Color value);
    void set(std::string_view name, const math::Mat4& value);
    void set(std::string_view name, std::span<const float> values);

    // Sets a texture of the surface shader by name, or takes it away with an empty texture, which leaves a white texel in its place. Throws as `set` does for a shader without such a texture, and `std::invalid_argument` for a texture of another kind than the shader declares.
    void setTexture(std::string_view name, graphics::Texture texture);

    // The numbers of a uniform, zero until it is set, and the texture set by a name, or an empty texture. Both throw as `set` and `setTexture` do.
    [[nodiscard]] std::vector<float> get(std::string_view name) const;
    [[nodiscard]] graphics::Texture getTexture(std::string_view name) const;

    // The surface shader whose uniforms and textures the material sets. Throws `std::logic_error` for a material without a surface shader.
    [[nodiscard]] const graphics::Shader& getValuedShader() const;

    // The bytes of the uniform blocks of the surface shader, one after another in the order of `Shader::getBlocks`, each at its size, with the values that fit their uniforms and what the shader gives the others, which the renderer hands each block of a draw. The bytes stay until the values or the shader change.
    [[nodiscard]] std::span<const std::byte> getUniformBytes() const;

    // The texture set for a texture slot of the surface shader, or an empty texture.
    [[nodiscard]] graphics::Texture getTextureAt(int slot) const;

    [[nodiscard]] bool operator==(const Material3D& other) const noexcept {
        return state == other.state;
    }

  private:
    struct State;

  public:
    // Refers to a material without keeping it, so what follows the materials of an app never holds the textures of one that the app let go.
    class Weak final {
      public:
        explicit Weak(const Material3D& material) noexcept : state(material.state) {}

        // The material, or an invalid one once nothing keeps it.
        [[nodiscard]] Material3D lock() const noexcept {
            return Material3D(state.lock());
        }

      private:
        std::weak_ptr<State> state;
    };

  private:
    explicit Material3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    // Declares one option as a property that tools read and change through `getOption` and `setOption`, kept and shown, and animated when it is a number or a color.
    template <auto Member> static void describeOption(core::TypeBuilder<Material3D>& type, std::string name, core::TypeDescriptor::PropertyOptions options = {}) {
        using Value = OptionValue<Member>;
        options.flags = {.serialize = true, .animate = std::is_same_v<Value, float> || std::is_same_v<Value, math::Color>, .inspect = true};
        type.template property<&Material3D::getOption<Member>, &Material3D::setOption<Member>>(std::move(name), std::move(options));
    }

    static void check(const Options& options);
    static void checkShader(const graphics::Shader& shader);
    static void checkBlendEquation(const BlendEquation& equation);
    static void checkRaw(const Options& options);
    static void checkModel(const Options& options);
    static void checkContour(const Options& options);
    static void checkWireframe(const Options& options);
    void followWireframe() const;
    void takeOptions(const Options& value);
    // Notes a change of the options or the values, which casts another shadow unless `casts` is false.
    void noteChange(bool casts = true) noexcept;

    // Whether options cast another shadow than the ones that the material holds.
    [[nodiscard]] bool castsOtherwise(const Options& value) const;
    [[nodiscard]] static bool isRawShader(const graphics::Shader& shader);
    [[nodiscard]] static bool declares(const graphics::Shader& shader, std::string_view feature);

    // The bits of what the variants of the shader take, under the version of the contents of the shader.
    static constexpr std::uint64_t kShellsTrait = 1U << 0U;
    static constexpr std::uint64_t kBarycentricTrait = 1U << 1U;
    static constexpr std::uint64_t kCasterTrait = 1U << 2U;
    static constexpr std::uint64_t kRawTrait = 1U << 3U;
    static constexpr unsigned kTraitsVersionShift = 32;

    [[nodiscard]] std::uint64_t readTraits(const graphics::Shader& shader) const;
    static void checkTexture(const graphics::Texture& texture, std::string_view role);
    static void checkData(const graphics::Texture& texture, std::string_view role);
    static void checkExtensions(const Options& options);
    static void checkTransform(const TextureTransform& transform);
    static void checkShare(float value, std::string_view name);

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Material3D::Model> : EnumTable<haylen::graphics3d::Material3D::Model> {
    static constexpr std::array<Entry, 11> kNames{{{"lit", Value::Lit}, {"unlit", Value::Unlit}, {"lambert", Value::Lambert}, {"blinnPhong", Value::BlinnPhong}, {"toon", Value::Toon}, {"hair", Value::Hair}, {"shadowOnly", Value::ShadowOnly}, {"normal", Value::Normal}, {"depth", Value::Depth}, {"distance", Value::Distance}, {"matcap", Value::Matcap}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::EnvironmentMapping> : EnumTable<haylen::graphics3d::Material3D::EnvironmentMapping> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"reflection", Value::Reflection}, {"refraction", Value::Refraction}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::EnvironmentBlend> : EnumTable<haylen::graphics3d::Material3D::EnvironmentBlend> {
    static constexpr std::array<Entry, 3> kNames{{{"multiply", Value::Multiply}, {"mix", Value::Mix}, {"add", Value::Add}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::AlphaMode> : EnumTable<haylen::graphics3d::Material3D::AlphaMode> {
    static constexpr std::array<Entry, 4> kNames{{{"opaque", Value::Opaque}, {"mask", Value::Mask}, {"hashed", Value::Hashed}, {"blend", Value::Blend}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::Projection> : EnumTable<haylen::graphics3d::Material3D::Projection> {
    static constexpr std::array<Entry, 3> kNames{{{"uv", Value::Uv}, {"world", Value::World}, {"object", Value::Object}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::ContourUnit> : EnumTable<haylen::graphics3d::Material3D::ContourUnit> {
    static constexpr std::array<Entry, 2> kNames{{{"meters", Value::Meters}, {"points", Value::Points}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::NormalSpace> : EnumTable<haylen::graphics3d::Material3D::NormalSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"tangent", Value::Tangent}, {"object", Value::Object}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::Refraction> : EnumTable<haylen::graphics3d::Material3D::Refraction> {
    static constexpr std::array<Entry, 3> kNames{{{"thin", Value::Thin}, {"sphere", Value::Sphere}, {"planar", Value::Planar}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::ShadowFaces> : EnumTable<haylen::graphics3d::Material3D::ShadowFaces> {
    static constexpr std::array<Entry, 4> kNames{{{"auto", Value::Auto}, {"front", Value::Front}, {"back", Value::Back}, {"both", Value::Both}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::Blend> : EnumTable<haylen::graphics3d::Material3D::Blend> {
    static constexpr std::array<Entry, 6> kNames{{{"normal", Value::Normal}, {"additive", Value::Additive}, {"subtractive", Value::Subtractive}, {"multiply", Value::Multiply}, {"premultiplied", Value::Premultiplied}, {"custom", Value::Custom}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::DepthTest> : EnumTable<haylen::graphics3d::Material3D::DepthTest> {
    static constexpr std::array<Entry, 8> kNames{{{"nearer", Value::Nearer}, {"nearerOrEqual", Value::NearerOrEqual}, {"equal", Value::Equal}, {"farther", Value::Farther}, {"fartherOrEqual", Value::FartherOrEqual}, {"notEqual", Value::NotEqual}, {"always", Value::Always}, {"never", Value::Never}}};
};

template <> struct EnumNames<haylen::graphics3d::Material3D::DepthWrite> : EnumTable<haylen::graphics3d::Material3D::DepthWrite> {
    static constexpr std::array<Entry, 4> kNames{{{"auto", Value::Auto}, {"always", Value::Always}, {"never", Value::Never}, {"prepass", Value::Prepass}}};
};

} // namespace haylen::core
