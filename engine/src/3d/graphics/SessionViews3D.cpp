#include "3d/graphics/SessionViews3D.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/graphics/EnvironmentBaker3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ExternalTexture.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "math/HalfFloat.hpp"
#include "math/Panorama3D.hpp"

namespace haylen::graphics3d {

// The views that share one image draw into it as one group, two views whose images are the two layers of one image draw as a pair of eyes, and a frame that nobody sees draws nothing.
void SessionViews3D::render(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, const Camera3D& camera, const Renderer3D::SessionOptions& options, std::uint64_t frame) {
    if (camera.stereo) {
        throw std::invalid_argument("The camera of an XR session draws the eyes that the runtime gives, so it takes no stereo.");
    }

    const std::span<const xr::Session::Target> targets = session.getTargets();
    if (targets.size() > kMaxViews) {
        throw std::invalid_argument("The frame of the XR session has more views than the 3D renderer draws.");
    }

    const std::string_view api = core::EnumNames<gpu::Api>::name(device.getGpu().getApi());
    for (const xr::Session::Target& target : targets) {
        const bool window = target.kind == xr::SessionClient::TargetKind::Window;
        if (!window && core::EnumNames<gpu::Api>::name(target.api) != api) {
            throw std::invalid_argument("The XR runtime \"" + session.getRuntime() + "\" hands images of the graphics API \"" + std::string(core::EnumNames<gpu::Api>::name(target.api)) + "\", while the app draws through \"" + std::string(api) + "\".");
        }
    }

    if (targets.empty()) {
        return;
    }

    // The runtime may reproject the frame by the depth of the eyes, which spans the planes of the camera.
    placeEyes(session, camera, options);
    renderer.noteActiveView(world, eyes.front(), {static_cast<float>(targets.front().width), static_cast<float>(targets.front().height)});
    if (options.lightEstimate && session.getLight()) {
        followLight(session, *world, camera);
    }

    placeGroup(camera);
    session.setDepthRange(camera.nearPlane, camera.farPlane);
    followLayers(session, camera);
    std::array<std::optional<std::size_t>, kMaxViews> leaders{};
    for (std::size_t index = 0; index < targets.size(); ++index) {
        const auto earlier = targets.begin() + static_cast<std::ptrdiff_t>(index);
        const bool first = std::none_of(targets.begin(), earlier, [&](const xr::Session::Target& other) { return xr::RuntimeImages::isSameImage(other, targets[index]); });
        if (first) {
            leaders[index] = drawImage(renderer, world, session, index, options, frame);
        }
    }

    if (targets.size() == 2 && leaders[0] && leaders[1] && isLayerPair(targets[0], targets[1])) {
        renderer.pairEyes(*leaders[0], *leaders[1]);
    }

    if (options.mirror) {
        mirror(renderer, world, camera, options);
    }
}

// Each eye looks from the camera moved and turned by the pose of its view, through the angles of its edges, into its viewport of its image, and sees for the left eye at an even index and the right eye at an odd one, as the views of a session alternate.
void SessionViews3D::placeEyes(const xr::Session& session, const Camera3D& camera, const Renderer3D::SessionOptions& options) {
    const std::span<const xr::Session::View> views = session.getViews();
    const std::span<const xr::Session::Target> targets = session.getTargets();
    viewCount = targets.size();
    for (std::size_t index = 0; index < viewCount; ++index) {
        const xr::Session::View& view = views[index];
        const xr::Session::Target& target = targets[index];
        Camera3D& eye = eyes[index];
        eye = camera;
        eye.position = camera.position + camera.rotation.rotate(view.pose.position);
        eye.rotation = camera.rotation * view.pose.orientation;
        eye.projection = Camera3D::Projection::Frustum;
        eye.edges = {.left = view.fov.x, .right = view.fov.y, .bottom = view.fov.w, .top = view.fov.z};
        eye.stereoEye = index % 2 == 0 ? Camera3D::Eye::Left : Camera3D::Eye::Right;
        const auto width = static_cast<float>(target.width);
        const auto height = static_cast<float>(target.height);
        eye.viewport = {target.viewport.x / width, target.viewport.y / height, target.viewport.width / width, target.viewport.height / height};
        eye.scissor.reset();
    }

    if (options.cameraImage) {
        for (const xr::Session::Camera& image : session.getCameras()) {
            if (image.view < viewCount) {
                showCameraImage(eyes[image.view], image);
            }
        }
    }

    if (options.depthOcclusion) {
        for (const xr::Session::Depth& depth : session.getDepths()) {
            if (depth.view < viewCount) {
                showDepth(eyes[depth.view], depth);
            }
        }
    }
}

// The image of the camera fills the view through the terms of its texture coordinates, as light of its colors over the exposure of the eye, so the image shows as the camera took it whatever exposure the light of the room asks for, while the tone mapping of the eye takes it as it takes every background.
void SessionViews3D::showCameraImage(Camera3D& eye, const xr::Session::Camera& image) {
    eye.clear = Camera3D::Clear::Image;
    eye.background = {
        .image = image.texture->getTexture(device),
        .fit = Camera3D::BackgroundFit::Stretch,
        .intensity = 1.0F / eye.getAppliedExposure(),
        .transform = math::Mat3::fromColumns({image.u.x, image.v.x, 0.0F}, {image.u.y, image.v.y, 0.0F}, {image.u.z, image.v.z, 1.0F}),
    };
}

// The depth of a view reaches the GPU as half floats once for each revision, into a texture that keeps its size while the size of the depth stays, and reads its nearest pixel, as the depth that the runtime measured holds no values between its pixels.
void SessionViews3D::showDepth(Camera3D& eye, const xr::Session::Depth& depth) {
    DepthImage& image = depthImages[depth.view];
    const bool sameSize = image.texture.isValid() && image.texture.getWidth() == depth.width && image.texture.getHeight() == depth.height;
    if (!sameSize || image.revision != depth.revision) {
        halves.resize(depth.meters.size());
        std::ranges::transform(depth.meters, halves.begin(), [](float meters) { return math::HalfFloat::fromFloat(meters); });
        if (sameSize) {
            device.updateTexture(image.texture, std::span(reinterpret_cast<const std::uint8_t*>(halves.data()), halves.size() * sizeof(std::uint16_t)));
        } else {
            image.texture = device.createDynamicDistanceTexture(depth.width, depth.height, halves, {.filter = graphics::Texture::Filter::Nearest});
        }

        image.revision = depth.revision;
    }

    eye.background.depth = image.texture;
    eye.background.depthTransform = math::Mat3::fromColumns({depth.u.x, depth.v.x, 0.0F}, {depth.u.y, depth.v.y, 0.0F}, {depth.u.z, depth.v.z, 1.0F});
}

// The eyes take an environment of the session, which keeps the sky of the environment of the camera or the world, or a dark sky without reflections where neither has one, with the ambient light of the room, whose harmonics turn from the space of the session into the world by the turn of the camera around the up axis and then back by the rotation of the sky, which the views turn them with again. The environment bakes its sky once, and a change of the light works out its harmonics alone.
void SessionViews3D::followLight(const xr::Session& session, const RenderWorld3D& world, const Camera3D& camera) {
    const xr::Session::Light& light = *session.getLight();
    const std::optional<lighting3d::Environment3D>& base = camera.environment ? camera.environment : world.getEnvironment();
    lighting3d::Environment3D::Options lit;
    if (base) {
        lit = base->getOptions();
        lit.rotation = camera.environment ? lit.rotation : (world.getEnvironmentRotation() * lit.rotation).getNormalized();
    } else {
        lit.color = math::Color::black();
        lit.reflectionIntensity = 0.0F;
        lit.resolution = lighting3d::Environment3D::kMinResolution;
    }

    if (light.harmonics) {
        std::array<std::array<float, 4>, 9> radiance{};
        for (std::size_t index = 0; index < radiance.size(); ++index) {
            const math::Vec3& value = (*light.harmonics)[index];
            radiance[index] = {value.x, value.y, value.z, 0.0F};
        }

        const std::array<std::array<float, 4>, 9> turned = EnvironmentBaker3D::turnIrradiance(radiance, (lit.rotation.getInverse() * math::Quat::fromAxisAngle(math::Vec3::up(), getYaw(camera.rotation))).getNormalized());
        for (std::size_t index = 0; index < turned.size(); ++index) {
            lit.ambientHarmonics[index] = {turned[index][0], turned[index][1], turned[index][2]};
        }

        lit.ambient = lighting3d::Environment3D::Ambient::Harmonics;
        lit.ambientIntensity = 1.0F;
    } else {
        // Light of one radiance from every side gives the illuminance of pi times that radiance.
        lit.ambient = lighting3d::Environment3D::Ambient::Color;
        lit.ambientColor = light.ambientColor;
        lit.ambientIntensity = light.ambientIntensity / std::numbers::pi_v<float>;
    }

    if (!estimate) {
        estimate = lighting3d::Environment3D::create(lit);
    } else if (estimate->getOptions() != lit) {
        estimate->setOptions(lit);
    }

    for (std::size_t index = 0; index < viewCount; ++index) {
        eyes[index].environment = estimate;
    }
}

// The turn around the up axis that takes the forward direction to the direction the rotation looks along on the ground.
float SessionViews3D::getYaw(const math::Quat& rotation) noexcept {
    const math::Vec3 forward = rotation.rotate(math::Vec3::forward());
    return std::atan2(-forward.x, -forward.z);
}

// The group camera looks from behind the eyes, as far back as the outer edges of the eyes need to meet its own edges, so its sight holds the sight of every eye from its near plane on.
void SessionViews3D::placeGroup(const Camera3D& camera) {
    const std::span<const Camera3D> placed(eyes.data(), viewCount);
    math::Vec3 middle;
    Camera3D::Edges edges = placed.front().edges;
    for (const Camera3D& eye : placed) {
        middle = middle + eye.position;
        edges.left = std::min(edges.left, eye.edges.left);
        edges.right = std::max(edges.right, eye.edges.right);
        edges.bottom = std::min(edges.bottom, eye.edges.bottom);
        edges.top = std::max(edges.top, eye.edges.top);
    }

    middle = middle / static_cast<float>(viewCount);
    head = middle;
    const math::Quat turn = placed.front().rotation;
    const math::Quat inverse = turn.getInverse();
    float back = 0.0F;
    for (const Camera3D& eye : placed) {
        const math::Vec3 offset = inverse.rotate(eye.position - middle);
        const float sideways = std::abs(offset.x) / std::tan(std::abs(offset.x < 0.0F ? edges.left : edges.right));
        const float upwards = std::abs(offset.y) / std::tan(std::abs(offset.y < 0.0F ? edges.bottom : edges.top));
        back = std::max({back, offset.x == 0.0F ? 0.0F : sideways, offset.y == 0.0F ? 0.0F : upwards});
    }

    group = camera;
    group.position = middle + turn.rotate(math::Vec3{0.0F, 0.0F, back});
    group.rotation = turn;
    group.projection = Camera3D::Projection::Frustum;
    group.edges = edges;
    group.nearPlane = camera.nearPlane + back;
    group.farPlane = camera.farPlane + back;
    group.viewport = {0.0F, 0.0F, 1.0F, 1.0F};
    group.scissor.reset();
}

// The window takes the views of an inline session as the destination of the frame, and every other image is a capture of its own, into which each eye then draws the layers that the runtime does not compose. Returns the view of the first eye that shows, which leads the others.
std::optional<std::size_t> SessionViews3D::drawImage(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const xr::Session& session, std::size_t first, const Renderer3D::SessionOptions& options, std::uint64_t frame) {
    const std::span<const xr::Session::Target> targets = session.getTargets();
    const xr::Session::Target& image = targets[first];
    std::size_t count = 0;
    for (std::size_t index = first; index < targets.size(); ++index) {
        if (xr::RuntimeImages::isSameImage(targets[index], image)) {
            drawn[count] = &eyes[index];
            ++count;
        }
    }

    const std::span<const Camera3D* const> subcameras(drawn.data(), count);
    const Renderer3D::ViewOptions viewOptions{.order = options.order};
    const bool window = image.kind == xr::SessionClient::TargetKind::Window;
    if (!window) {
        composer.beginCapture(images.find(image, frame));
    }

    const std::optional<std::size_t> leader = renderer.addGroup(world, group, subcameras, viewOptions);
    for (std::size_t index = 0; index < count; ++index) {
        drawLayers(renderer, *drawn[index], options.order);
    }

    if (!window) {
        composer.endCapture();
    }

    return leader;
}

// The mirror shows the first eye with its vertical field of view in the shape of the viewport of the camera, so the window never stretches it, with the layers that the eye sees.
void SessionViews3D::mirror(Renderer3D& renderer, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, const Renderer3D::SessionOptions& options) {
    const Camera3D& eye = eyes.front();
    mirrored = eye;
    mirrored.projection = Camera3D::Projection::Perspective;
    mirrored.fieldOfView = eye.edges.top - eye.edges.bottom;
    mirrored.fovAxis = Camera3D::FovAxis::Vertical;
    mirrored.viewport = camera.viewport;
    mirrored.scissor = camera.scissor;
    renderer.render(world, mirrored, {.order = options.order});
    drawLayers(renderer, mirrored, options.order);
}

// A layer that left its session leaves the world of the layers, whose surfaces hold its image.
void SessionViews3D::dropLayers() noexcept {
    for (std::size_t index = layers.size(); index > 0; --index) {
        const std::shared_ptr<xr::Layer> layer = layers[index - 1].layer.lock();
        if (layer != nullptr && !layer->isRemoved() && !layer->isComposed()) {
            continue;
        }

        for (const MeshInstance3D instance : layers[index - 1].instances) {
            layerWorld->remove(instance);
        }

        layers.erase(layers.begin() + static_cast<std::ptrdiff_t>(index - 1));
    }
}

// The drawn layers follow the layers that the runtime does not compose in the order of the session, each with the shape that the app gave it last.
void SessionViews3D::followLayers(const xr::Session& session, const Camera3D& camera) {
    dropLayers();
    const std::span<const std::shared_ptr<xr::Layer>> current = session.getLayers();
    const float far = getFarDistance(camera);
    std::size_t placed = 0;
    for (const std::shared_ptr<xr::Layer>& layer : current) {
        if (layer->isComposed()) {
            continue;
        }

        auto found = std::ranges::find_if(layers, [&layer](const DrawnLayer& entry) { return entry.layer.lock() == layer; });
        if (found == layers.end()) {
            if (layerWorld == nullptr) {
                layerWorld = std::make_shared<RenderWorld3D>();
            }

            layers.push_back({.layer = layer, .shape = {}, .far = 0.0F, .instances = {}});
            found = layers.end() - 1;
        }

        std::iter_swap(layers.begin() + static_cast<std::ptrdiff_t>(placed), found);
        DrawnLayer& entry = layers[placed];
        const bool rebuilt = entry.instances.empty() || !isSameShape(entry.shape, layer->getShape()) || (isFar(entry.shape) && entry.far != far);
        if (rebuilt) {
            buildLayer(entry, *layer, far);
        }

        entry.shape = layer->getShape();
        placeLayer(entry, placed, session, camera);
        ++placed;
    }
}

// A layer takes one instance for both eyes, whose material gives each eye its half of the image of a stereo layout, or one for each face of a cube.
void SessionViews3D::buildLayer(DrawnLayer& entry, const xr::Layer& layer, float far) {
    const xr::Layer::Shape& shape = layer.getShape();
    const bool cube = shape.kind == xr::Layer::Kind::Cube;
    const std::size_t count = cube ? xr::Layer::kFaces : 1;
    const ImageLayout3D imageLayout = getImageLayout(shape.layout);

    for (std::size_t part = 0; part < count; ++part) {
        const Mesh3D mesh = Mesh3D::create(device, makeMesh(shape, far, part), {.contour = false, .label = "haylen-xr-layer"});
        const graphics::RenderTarget& target = cube ? layer.getFaceTarget(part) : layer.getTarget();
        if (part < entry.instances.size()) {
            layerWorld->setMesh(entry.instances[part], mesh);
            continue;
        }

        const Material3D::Options surface{.model = Material3D::Model::Unlit, .baseColorTexture = target.getTexture(), .imageLayout = imageLayout, .alphaMode = Material3D::AlphaMode::Blend, .doubleSided = true, .singlePass = true};
        entry.instances.push_back(layerWorld->add({.mesh = mesh, .materials = {Material3D::create(surface)}, .castsShadows = false}));
    }

    entry.far = far;
}

// A layer lies at its pose in its space, which the session locates in its own space, and the camera places the space of the session in the world, while a layer infinitely far stays around the head of the viewer.
void SessionViews3D::placeLayer(const DrawnLayer& entry, std::size_t index, const xr::Session& session, const Camera3D& camera) {
    const xr::Layer::Shape& shape = entry.shape;
    math::Vec3 position = shape.pose.position;
    math::Quat rotation = shape.pose.orientation;
    if (shape.space != session.getSpace()) {
        const xr::Session::Location located = session.locate(shape.space);
        position = located.pose.position + located.pose.orientation.rotate(position);
        rotation = located.pose.orientation * rotation;
    }

    position = isFar(shape) ? head : camera.position + camera.rotation.rotate(position);
    const math::Mat4 transform = math::Mat4::compose(position, camera.rotation * rotation, math::Vec3{1.0F, 1.0F, 1.0F});
    const std::uint32_t bits = getLayerBit(index);
    for (const MeshInstance3D instance : entry.instances) {
        layerWorld->setTransform(instance, transform);
        if (layerWorld->getLayers(instance) != bits) {
            layerWorld->setLayers(instance, bits);
        }
    }
}

// Each layer draws in a view of its own over what the eye drew, which clears only the depth, in the colors of its image without any tone mapping.
void SessionViews3D::drawLayers(Renderer3D& renderer, const Camera3D& eye, int order) {
    if (layers.empty()) {
        return;
    }

    layerEye.position = eye.position;
    layerEye.stereoEye = eye.stereoEye;
    layerEye.rotation = eye.rotation;
    layerEye.projection = eye.projection;
    layerEye.fieldOfView = eye.fieldOfView;
    layerEye.fovAxis = eye.fovAxis;
    layerEye.edges = eye.edges;
    layerEye.nearPlane = eye.nearPlane;
    layerEye.farPlane = eye.farPlane;
    layerEye.logarithmicDepth = eye.logarithmicDepth;
    layerEye.viewport = eye.viewport;
    layerEye.scissor = eye.scissor;
    layerEye.outputColorSpace = eye.outputColorSpace;
    layerEye.clear = Camera3D::Clear::Depth;
    layerEye.post.toneMapping = "none";
    for (std::size_t index = 0; index < layers.size(); ++index) {
        layerEye.layers = getLayerBit(index);
        renderer.render(layerWorld, layerEye, {.order = order});
    }
}

void SessionViews3D::endFrame(std::uint64_t frame) noexcept {
    images.endFrame(frame);
    dropLayers();
}

// A layer infinitely far lies halfway to the far plane, or a thousand times the near plane away under a far plane at infinity, where the eyes see it without parallax.
float SessionViews3D::getFarDistance(const Camera3D& camera) noexcept {
    return std::isfinite(camera.farPlane) ? 0.5F * camera.farPlane : 1000.0F * camera.nearPlane;
}

// The meshes face the viewer at the middle of their shape: a quad toward positive z, and the inside of a cylinder, of a sphere and of a cube, whose sections center on negative z.
MeshData3D SessionViews3D::makeMesh(const xr::Layer::Shape& shape, float far, std::size_t part) {
    MeshData3D mesh;
    const Primitives3D::SurfaceOptions grid{.tangents = false};
    switch (shape.kind) {
    case xr::Layer::Kind::Quad:
        mesh = Primitives3D::quad({.size = {shape.width, shape.height}, .tangents = false});
        break;
    case xr::Layer::Kind::Cylinder: {
        const float height = shape.radius * shape.centralAngle / shape.aspectRatio;
        const int columns = std::max(1, static_cast<int>(std::ceil(shape.centralAngle / kSegmentAngle)));
        // clang-format off
        mesh = Primitives3D::parametric([&shape, height](float u, float v) {
            const float angle = (u - 0.5F) * shape.centralAngle;
            return math::Vec3{shape.radius * std::sin(angle), (v - 0.5F) * height, -shape.radius * std::cos(angle)};
        }, {.columns = columns, .rows = 1, .tangents = false});
        // clang-format on
        break;
    }
    case xr::Layer::Kind::Equirect: {
        const float radius = shape.radius > 0.0F ? shape.radius : far;
        const float span = shape.upperVerticalAngle - shape.lowerVerticalAngle;
        const int columns = std::max(1, static_cast<int>(std::ceil(shape.centralHorizontalAngle / kSegmentAngle)));
        const int rows = std::max(1, static_cast<int>(std::ceil(span / kSegmentAngle)));
        // clang-format off
        mesh = Primitives3D::parametric([&shape, radius, span](float u, float v) {
            const float across = (u - 0.5F) * shape.centralHorizontalAngle;
            const float up = shape.lowerVerticalAngle + v * span;
            return math::Vec3{radius * std::cos(up) * std::sin(across), radius * std::sin(up), -radius * std::cos(up) * std::cos(across)};
        }, {.columns = columns, .rows = rows, .tangents = false});
        // clang-format on
        break;
    }
    case xr::Layer::Kind::Cube: {
        const float half = far / std::sqrt(3.0F);
        const int face = static_cast<int>(part);
        // clang-format off
        mesh = Primitives3D::parametric([half, face](float u, float v) {
            return math::Panorama3D::getCubeDirection(face, 2.0F * u - 1.0F, 1.0F - 2.0F * v) * half;
        }, grid);
        // clang-format on
        return mesh;
    }
    }

    return mesh;
}

// Two images of a runtime are the two layers of one image, the first eye in the first layer, when they name the same images of the graphics API of two layers, in the same size, formats and foveation.
bool SessionViews3D::isLayerPair(const xr::Session::Target& first, const xr::Session::Target& second) noexcept {
    const bool sameImage = first.kind == second.kind && first.color == second.color && first.depth == second.depth && first.layers == 2 && second.layers == 2;
    const bool sameShape = first.width == second.width && first.height == second.height && first.colorFormat == second.colorFormat && first.depthFormat == second.depthFormat && first.foveation == second.foveation;
    return sameImage && sameShape && first.layer == 0 && second.layer == 1;
}

bool SessionViews3D::isFar(const xr::Layer::Shape& shape) noexcept {
    return shape.kind == xr::Layer::Kind::Cube || (shape.kind == xr::Layer::Kind::Equirect && shape.radius == 0.0F);
}

// The pose moves the instances, while every size and angle makes the meshes again.
bool SessionViews3D::isSameShape(const xr::Layer::Shape& first, const xr::Layer::Shape& second) noexcept {
    return first.kind == second.kind && first.layout == second.layout && first.width == second.width && first.height == second.height && first.radius == second.radius && first.centralAngle == second.centralAngle && first.aspectRatio == second.aspectRatio && first.centralHorizontalAngle == second.centralHorizontalAngle && first.upperVerticalAngle == second.upperVerticalAngle && first.lowerVerticalAngle == second.lowerVerticalAngle;
}

// Each layer takes a bit of the layers of the instances, so a view draws one layer at a time.
std::uint32_t SessionViews3D::getLayerBit(std::size_t layer) noexcept {
    return 1U << static_cast<std::uint32_t>(layer);
}

// The layout of a layer names the halves of its image as the layout of an image of 3D does.
ImageLayout3D SessionViews3D::getImageLayout(xr::Layer::Layout layout) noexcept {
    switch (layout) {
    case xr::Layer::Layout::Mono:
        return ImageLayout3D::Mono;
    case xr::Layer::Layout::SideBySide:
        return ImageLayout3D::SideBySide;
    case xr::Layer::Layout::TopAndBottom:
        return ImageLayout3D::TopAndBottom;
    }
    return ImageLayout3D::Mono;
}

} // namespace haylen::graphics3d
