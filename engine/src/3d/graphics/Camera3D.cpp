#include "haylen/3d/graphics/Camera3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Photometry.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

float Camera3D::Physical::getEv100() const {
    check();
    return math::Photometry::ev100FromCamera(aperture, shutterTime, iso);
}

void Camera3D::Physical::check() const {
    const auto positive = [](float value) { return std::isfinite(value) && value > 0.0F; };
    if (!(positive(focalLength) && positive(sensor.x) && positive(sensor.y) && positive(aperture) && positive(shutterTime) && positive(iso))) {
        throw std::invalid_argument("The focal length, the sensor, the aperture, the shutter time and the ISO of a physical camera must be finite numbers above 0.");
    }
}

// The corners of a rectangle meet at a right angle, within the rounding of floats that a person measures them with.
void Camera3D::Screen::check() const {
    const math::Vec3 across = lowerRight - lowerLeft;
    const math::Vec3 along = upperLeft - lowerLeft;
    const bool finite = lowerLeft.isFinite() && lowerRight.isFinite() && upperLeft.isFinite();
    if (!finite || across.isZero() || along.isZero() || std::abs(math::Vec3::dot(across.getNormalized(), along.getNormalized())) > kRightAngleTolerance) {
        throw std::invalid_argument("The corners of the screen of a camera must be finite points of a rectangle, the lower right and the upper left apart from the lower left at a right angle.");
    }
}

void Camera3D::Stereo::check() const {
    if (!(std::isfinite(eyeSeparation) && eyeSeparation > 0.0F && std::isfinite(convergence) && convergence > 0.0F)) {
        throw std::invalid_argument("The eye separation and the convergence of a stereo camera must be finite numbers of meters above 0.");
    }

    lenses.check();
}

void Camera3D::Lenses::check() const {
    const bool sized = std::isfinite(displayWidth) && std::isfinite(separation) && std::isfinite(displayDistance) && separation > 0.0F && displayWidth > separation && displayDistance > 0.0F;
    if (!sized || !std::isfinite(height)) {
        throw std::invalid_argument("The lenses of a stereo camera take a \"displayWidth\", a \"separation\" and a \"displayDistance\" of finite meters above 0, with the display wider than the separation, and a finite \"height\".");
    }

    if (!(fieldOfView > 0.0F && fieldOfView < math::Math::kPi)) {
        throw std::invalid_argument("The field of view of the lenses of a stereo camera must lie between 0 and half a turn, in radians.");
    }

    if (!(distortion.isFinite() && distortion.x >= 0.0F && distortion.y >= 0.0F && aberration.isFinite() && aberration.x > -1.0F && aberration.y > -1.0F)) {
        throw std::invalid_argument("The lenses of a stereo camera take a \"distortion\" of two finite numbers of 0 or more and an \"aberration\" of two finite numbers above -1.");
    }
}

float Camera3D::Lenses::distort(float tangent) const noexcept {
    const float square = tangent * tangent;
    return tangent * (1.0F + square * (distortion.x + square * distortion.y));
}

// The left eye looks through the lens on the left half of the display, whose inner edge is the middle of the display.
Camera3D::Edges Camera3D::Lenses::getDisplayEdges(Eye eye, float aspect) const {
    check();
    const float halfHeight = displayWidth / aspect * 0.5F;
    if (!(std::isfinite(halfHeight) && halfHeight > std::abs(height))) {
        throw std::invalid_argument("The centers of the lenses of a stereo camera lie outside its view. Give the \"lenses\" a \"height\" within half the height of the display.");
    }

    const float inner = std::atan(separation * 0.5F / displayDistance);
    const float outer = std::atan((displayWidth - separation) * 0.5F / displayDistance);
    const float bottom = -std::atan((halfHeight + height) / displayDistance);
    const float top = std::atan((halfHeight - height) / displayDistance);
    return eye == Eye::Left ? Edges{.left = -outer, .right = inner, .bottom = bottom, .top = top} : Edges{.left = -inner, .right = outer, .bottom = bottom, .top = top};
}

Camera3D::Edges Camera3D::Lenses::getEyeEdges(Eye eye, float aspect) const {
    const Edges plain = getDisplayEdges(eye, aspect);
    const float widest = fieldOfView * 0.5F;
    // clang-format off
    const auto see = [this, widest](float angle) { return std::clamp(std::atan(distort(std::tan(angle))), -widest, widest); };
    // clang-format on
    return {.left = see(plain.left), .right = see(plain.right), .bottom = see(plain.bottom), .top = see(plain.top)};
}

void Camera3D::Background::check() const {
    if (image.isValid() && image.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The background image of a camera must be a flat texture, not one of the kind \"{}\".", graphics::Texture::typeName(image.getType())));
    }

    if (image.isValid()) {
        image.getResource()->requireFilterable("The background image of a camera");
    }

    if (!(std::isfinite(intensity) && intensity >= 0.0F)) {
        throw std::invalid_argument("The intensity of the background of a camera must be a finite number of at least 0.");
    }

    if (!std::isfinite(rotation)) {
        throw std::invalid_argument("The rotation of the background of a camera must be a finite number of radians.");
    }

    if (!isAffine(transform) || !isAffine(depthTransform)) {
        throw std::invalid_argument("The transforms of the background of a camera must be 2D affine transforms of finite numbers, whose last row is 0, 0, 1.");
    }

    if (depth.isValid() && depth.getType() != gpu::Device::TextureType::Flat) {
        throw std::invalid_argument(std::format("The depth of the background of a camera must be a flat texture, not one of the kind \"{}\".", graphics::Texture::typeName(depth.getType())));
    }

    if (depth.isValid()) {
        depth.getResource()->requireFilterable("The depth of the background of a camera");
    }

    if (depth.isValid() && projection != BackgroundProjection::Flat) {
        throw std::invalid_argument("A panorama in the background of a camera takes no depth, which only a flat image of the view takes. Take the depth away, or make the background flat.");
    }
}

bool Camera3D::Background::isAffine(const math::Mat3& value) noexcept {
    const bool finite = std::ranges::all_of(value.values, [](float number) { return std::isfinite(number); });
    return finite && value.get(2, 0) == 0.0F && value.get(2, 1) == 0.0F && value.get(2, 2) == 1.0F;
}

bool Camera3D::Grading::isNeutral() const noexcept {
    const Grading neutral;
    return temperature == neutral.temperature && tint == neutral.tint && hue == neutral.hue && saturation == neutral.saturation && contrast == neutral.contrast && brightness == neutral.brightness && lift == neutral.lift && gamma == neutral.gamma && gain == neutral.gain && !lut.isValid();
}

// The white balance adapts the light through the cone responses of Bradford, the hue turns every color around the gray axis, and the saturation moves each color toward or away from the gray of its luminance in Rec. 709.
math::Mat3 Camera3D::Grading::getLightMatrix() const {
    check();
    const math::Mat3 balance = getAdaptation(getWhite(temperature, tint), getWhite(kNeutralTemperature, 0.0F));

    const float cosine = std::cos(hue);
    const float sine = std::sin(hue);
    const float third = 1.0F / 3.0F;
    const float root = std::sqrt(third);
    const float same = cosine + (1.0F - cosine) * third;
    const float ahead = (1.0F - cosine) * third - root * sine;
    const float behind = (1.0F - cosine) * third + root * sine;
    const math::Mat3 turn = math::Mat3::fromColumns({same, behind, ahead}, {ahead, same, behind}, {behind, ahead, same});

    const math::Vec3 luma{0.2126F, 0.7152F, 0.0722F};
    const float away = 1.0F - saturation;
    const math::Mat3 saturate = math::Mat3::fromColumns({away * luma.x + saturation, away * luma.x, away * luma.x}, {away * luma.y, away * luma.y + saturation, away * luma.y}, {away * luma.z, away * luma.z, away * luma.z + saturation});
    return saturate * turn * balance;
}

void Camera3D::Grading::check() const {
    if (!(temperature >= kMinTemperature && temperature <= kMaxTemperature)) {
        throw std::invalid_argument("The temperature of the grading of a camera must be from 1667 to 25000 kelvin.");
    }

    if (!(tint >= -1.0F && tint <= 1.0F) || !std::isfinite(hue)) {
        throw std::invalid_argument("The tint of the grading of a camera must be from -1 to 1, and its hue a finite number of radians.");
    }

    if (!(std::isfinite(saturation) && saturation >= 0.0F && std::isfinite(brightness) && brightness >= 0.0F && std::isfinite(contrast) && contrast > 0.0F)) {
        throw std::invalid_argument("The saturation and the brightness of the grading of a camera must be finite numbers of 0 or more, and its contrast a finite number above 0.");
    }

    const bool finite = lift.isFinite() && gamma.isFinite() && gain.isFinite();
    if (!finite || gamma.x <= 0.0F || gamma.y <= 0.0F || gamma.z <= 0.0F || gain.x < 0.0F || gain.y < 0.0F || gain.z < 0.0F) {
        throw std::invalid_argument("The lift of the grading of a camera must be finite, its gamma above 0 and its gain 0 or more on each channel.");
    }

    if (!(lutStrength >= 0.0F && lutStrength <= 1.0F)) {
        throw std::invalid_argument("The strength of the color table of the grading of a camera must be from 0 to 1.");
    }

    const bool cube = lut.isValid() && lut.getType() == gpu::Device::TextureType::Volume && lut.getWidth() == lut.getHeight() && lut.getWidth() == lut.getDepth();
    if (lut.isValid() && !cube) {
        throw std::invalid_argument("The color table of the grading of a camera must be a volume texture with as many slices as its side, as the asset \"colorLut\" makes it.");
    }

    if (lut.isValid()) {
        lut.getResource()->requireFilterable("The color table of the grading of a camera");
    }
}

// The locus of Planck through the cubic fit of Kim and others, with the tint moving the white along the y of its chromaticity, where more green asks the balance for more magenta.
math::Vec2 Camera3D::Grading::getWhite(float kelvin, float shift) noexcept {
    const double t = kelvin;
    const double x = t <= 4000.0 ? -0.2661239e9 / (t * t * t) - 0.2343589e6 / (t * t) + 0.8776956e3 / t + 0.179910 : -3.0258469e9 / (t * t * t) + 2.1070379e6 / (t * t) + 0.2226347e3 / t + 0.240390;
    double y = 0.0;
    if (t <= 2222.0) {
        y = -1.1063814 * x * x * x - 1.34811020 * x * x + 2.18555832 * x - 0.20219683;
    } else if (t <= 4000.0) {
        y = -0.9549476 * x * x * x - 1.37418593 * x * x + 2.09137015 * x - 0.16748867;
    } else {
        y = 3.0817580 * x * x * x - 5.87338670 * x * x + 3.75112997 * x - 0.37001483;
    }

    return {static_cast<float>(x), static_cast<float>(y + 0.05 * shift)};
}

// The matrix that takes linear light with the primaries of sRGB under the white `from` to the same light under the white `to`, through the cone responses of Bradford.
math::Mat3 Camera3D::Grading::getAdaptation(math::Vec2 from, math::Vec2 to) {
    const math::Mat3 bradford = math::Mat3::fromColumns({0.8951F, -0.7502F, 0.0389F}, {0.2664F, 1.7135F, -0.0685F}, {-0.1614F, 0.0367F, 1.0296F});
    const math::Vec3 source = bradford * math::Vec3{from.x / from.y, 1.0F, (1.0F - from.x - from.y) / from.y};
    const math::Vec3 target = bradford * math::Vec3{to.x / to.y, 1.0F, (1.0F - to.x - to.y) / to.y};
    const math::Mat3 scale = math::Mat3::scaling({target.x / source.x, target.y / source.y, target.z / source.z});

    const math::Mat3 toXyz = math::Mat3::fromColumns(math::ColorSpace::toXyz({1.0F, 0.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::Srgb), math::ColorSpace::toXyz({0.0F, 1.0F, 0.0F, 1.0F}, math::ColorSpace::Kind::Srgb), math::ColorSpace::toXyz({0.0F, 0.0F, 1.0F, 1.0F}, math::ColorSpace::Kind::Srgb));
    return toXyz.getInverse() * bradford.getInverse() * scale * bradford * toXyz;
}

void Camera3D::AutoExposure::check() const {
    if (!(std::isfinite(minStops) && std::isfinite(maxStops) && std::isfinite(compensation) && minStops <= maxStops)) {
        throw std::invalid_argument("The stops of the automatic exposure of a camera must be finite numbers, with the least at most the most.");
    }

    if (!(std::isfinite(speedUp) && speedUp > 0.0F && std::isfinite(speedDown) && speedDown > 0.0F)) {
        throw std::invalid_argument("The speeds of the automatic exposure of a camera must be finite numbers of stops each second above 0.");
    }
}

void Camera3D::lookAt(math::Vec3 target, math::Vec3 up) {
    const math::Vec3 direction = target - position;
    if (direction.isZero() || !direction.isFinite()) {
        throw std::invalid_argument("A camera cannot look at its own position, so the point it looks at must lie apart from it.");
    }

    rotation = math::Quat::lookRotation(direction, up);
}

void Camera3D::shiftOrigin(const math::DVec3& offset) noexcept {
    position = offset.rebase(position);
    screen = {.lowerLeft = offset.rebase(screen.lowerLeft), .lowerRight = offset.rebase(screen.lowerRight), .upperLeft = offset.rebase(screen.upperLeft)};
    if (obliquePlane) {
        obliquePlane = offset.rebase(*obliquePlane);
    }
    for (math::Plane3D& plane : clipPlanes) {
        plane = offset.rebase(plane);
    }
}

math::Vec3 Camera3D::getForward() const {
    return getOrientation().rotate(math::Vec3::forward());
}

math::Vec3 Camera3D::getRight() const {
    return getOrientation().rotate(math::Vec3::right());
}

math::Vec3 Camera3D::getUp() const {
    return getOrientation().rotate(math::Vec3::up());
}

audio::Listener Camera3D::getAudioListener() const {
    checkPosition();
    return {.position = position, .forward = getForward(), .up = getUp()};
}

math::Mat4 Camera3D::getWorldMatrix() const {
    checkPosition();
    return math::Mat4::fromLinear(getOrientation().toMatrix(), position);
}

math::Mat4 Camera3D::getViewMatrix() const {
    checkPosition();
    return getViewOf(getOrientation(), position);
}

// A screen projection faces its screen: its right axis runs along the lower edge, its up axis along the left edge, and it looks into the screen.
math::Quat Camera3D::getOrientation() const {
    if (projection != Projection::Screen) {
        const float length = rotation.getLength();
        if (length == 0.0F || !std::isfinite(length)) {
            throw std::invalid_argument("The rotation of a camera must be a finite quaternion longer than 0.");
        }

        return rotation.getNormalized();
    }

    screen.check();
    const math::Vec3 right = (screen.lowerRight - screen.lowerLeft).getNormalized();
    const math::Vec3 up = (screen.upperLeft - screen.lowerLeft).getNormalized();
    return math::Quat::fromMatrix(math::Mat3::fromColumns(right, up, math::Vec3::cross(right, up)));
}

math::Vec3 Camera3D::getEyePosition(Eye eye) const {
    const Stereo& eyes = getCheckedStereo();
    checkPosition();
    const float side = eye == Eye::Left ? -0.5F : 0.5F;
    return position + getRight() * (eyes.eyeSeparation * side);
}

math::Mat4 Camera3D::getEyeViewMatrix(Eye eye) const {
    return getViewOf(getOrientation(), getEyePosition(eye));
}

// A screen projection looks through its screen from each eye, so the views meet at the screen. The other projections shift the view of each eye toward the middle, so a point straight ahead at the convergence distance lands in the middle of both views, as the camera of one eye moved sideways sees it.
math::Mat4 Camera3D::getEyeProjectionMatrix(Eye eye, math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const {
    const Stereo& eyes = getCheckedStereo();
    if (eyes.layout == StereoLayout::Lenses) {
        Camera3D through = *this;
        through.projection = Projection::Frustum;
        through.edges = eyes.lenses.getEyeEdges(eye, size.x / size.y);
        return through.getProjectionMatrix(size, depthRange, reversedDepth);
    }

    if (projection == Projection::Screen) {
        screen.check();
        return makeScreenProjection(getEyePosition(eye), depthRange, reversedDepth);
    }

    math::Mat4 result = getProjectionMatrix(size, depthRange, reversedDepth);
    const float halfWidth = projection == Projection::Perspective ? std::tan(getVerticalFieldOfView(size.x / size.y) * 0.5F) * size.x / size.y : (std::tan(edges.right) - std::tan(edges.left)) * 0.5F;
    const float offset = eyes.eyeSeparation * (eye == Eye::Left ? -0.5F : 0.5F);
    const float shift = offset / (eyes.convergence * halfWidth);
    for (std::size_t column = 0; column < 4; ++column) {
        result.values[column * 4] += shift * result.values[column * 4 + 3];
    }

    return result;
}

const Camera3D::Stereo& Camera3D::getCheckedStereo() const {
    if (!stereo) {
        throw std::invalid_argument("The camera has no stereo. Give it the eye separation and the convergence of its \"stereo\" first.");
    }

    if (projection == Projection::Orthographic) {
        throw std::invalid_argument("A stereo camera needs a perspective, a frustum or a screen projection, since an orthographic view shows no depth to the eyes.");
    }

    stereo->check();
    return *stereo;
}

math::Mat4 Camera3D::getViewOf(const math::Quat& orientation, math::Vec3 from) noexcept {
    const math::Mat3 inverseTurn = orientation.toMatrix().getTransposed();
    return math::Mat4::fromLinear(inverseTurn, -(inverseTurn * from));
}

float Camera3D::getVerticalFieldOfView(float aspect) const {
    if (!(std::isfinite(aspect) && aspect > 0.0F)) {
        throw std::invalid_argument("The aspect of the view of a camera must be a finite number above 0.");
    }

    float span = fieldOfView;
    if (physical) {
        physical->check();
        const float side = fovAxis == FovAxis::Vertical ? physical->sensor.y : physical->sensor.x;
        span = 2.0F * std::atan(side / (2.0F * physical->focalLength));
    } else {
        checkFieldOfView(span);
    }

    if (fovAxis == FovAxis::Vertical) {
        return span;
    }

    return 2.0F * std::atan(std::tan(span * 0.5F) / aspect);
}

void Camera3D::checkPosition() const {
    if (!position.isFinite()) {
        throw std::invalid_argument("The position of a camera must hold finite numbers.");
    }
}

void Camera3D::checkSamples(int value) {
    if (value != 1 && value != 2 && value != 4 && value != 8) {
        throw std::invalid_argument("The samples of a camera must be 1, 2, 4 or 8.");
    }
}

void Camera3D::checkResolutionScale(float value) {
    if (!(std::isfinite(value) && value >= 0.25F && value <= 4.0F)) {
        throw std::invalid_argument("The resolution scale of a camera must be a number from 0.25 to 4.");
    }
}

void Camera3D::checkRenderHeight(int value) {
    if (value < 1) {
        throw std::invalid_argument("The render height of a camera must be a whole number of pixels of 1 or more.");
    }
}

void Camera3D::checkSharpness(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The sharpness of a camera must be a number from 0 to 1.");
    }
}

void Camera3D::checkShadingRateContrast(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The contrast of the shading rates of a camera must be a number from 0 to 1.");
    }
}

void Camera3D::checkScale() const {
    checkResolutionScale(resolutionScale);
    checkSharpness(sharpness);
    checkShadingRateContrast(shadingRateContrast);
    if (pathTracing) {
        pathTracing->check();
    }

    if (renderHeight) {
        checkRenderHeight(*renderHeight);
    }
}

void Camera3D::checkClipPlanes(const std::vector<math::Plane3D>& value) {
    ClipPlanes3D::check(value);
}

void Camera3D::checkLodFadeDuration(float value) {
    if (!(std::isfinite(value) && value >= 0.0F)) {
        throw std::invalid_argument("The seconds in which the levels of detail of a camera change must be a finite number of 0 or more.");
    }
}

void Camera3D::checkColorFormat(gpu::Device::PixelFormat value) {
    if (std::ranges::find(kColorFormats, value) == kColorFormats.end()) {
        throw std::invalid_argument(std::format("A camera draws its light into \"rgba16Float\", \"rg11B10Float\" or \"rgba8Srgb\", not into \"{}\".", core::EnumNames<gpu::Device::PixelFormat>::name(value)));
    }
}

void Camera3D::checkLogarithmicDepth() const {
    if (!logarithmicDepth || projection == Projection::Orthographic) {
        return;
    }

    if (!(std::isfinite(nearPlane) && nearPlane > 0.0F && std::isfinite(farPlane) && farPlane > nearPlane)) {
        throw std::invalid_argument("A camera with logarithmic depth needs a near plane above 0 meters and a finite far plane past it, where its view ends.");
    }

    if (obliquePlane) {
        throw std::invalid_argument("A camera with logarithmic depth cannot take an oblique plane, since logarithmic depth replaces the depth that the oblique plane clips with.");
    }
}

void Camera3D::describe(core::TypeBuilder<Camera3D>& type) {
    type.name("Camera3D");
    type.field<&Camera3D::position>("position", {.unit = "meters"}).field<&Camera3D::rotation>("rotation").field<&Camera3D::projection>("projection");
    type.field<&Camera3D::fieldOfView>("fieldOfView", {.unit = "radians"}).field<&Camera3D::fovAxis>("fovAxis").field<&Camera3D::orthographicSize>("orthographicSize", {.unit = "meters"});
    type.field<&Camera3D::nearPlane>("nearPlane", {.unit = "meters"}).field<&Camera3D::farPlane>("farPlane", {.unit = "meters"}).field<&Camera3D::exposure>("exposure");
}

void Camera3D::cut() noexcept {
    ++cuts;
}

void Camera3D::checkBackground() const {
    if (clear == Clear::Image && !background.image.isValid()) {
        throw std::invalid_argument("A camera that clears to an image needs a background image. Set the image of its background, or clear to a color.");
    }

    if (background.depth.isValid() && logarithmicDepth && projection != Projection::Orthographic) {
        throw std::invalid_argument("A camera with logarithmic depth takes no depth of its background. Turn its logarithmic depth off, or take the depth of its background away.");
    }

    if (background.depth.isValid() && obliquePlane) {
        throw std::invalid_argument("A camera with an oblique plane takes no depth of its background, since the oblique plane bends the depth that the distances of the background turn into. Take the oblique plane or the depth of its background away.");
    }

    if (clear == Clear::Image || background.depth.isValid()) {
        background.check();
    }
}

void Camera3D::checkEffects() const {
    if (!effects.empty() && obliquePlane) {
        throw std::invalid_argument("A camera with effects cannot take an oblique plane, since the oblique plane bends the depth that the effects read the distance of each surface from.");
    }
}

float Camera3D::getAppliedExposure() const {
    if (physical) {
        return math::Photometry::exposure(physical->getEv100());
    }

    checkExposure(exposure);
    return exposure;
}

math::Mat4 Camera3D::getProjectionMatrix(math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const {
    if (!(size.x > 0.0F && size.y > 0.0F && std::isfinite(size.x) && std::isfinite(size.y))) {
        throw std::invalid_argument("The view of a camera must be a finite number of pixels above 0 on both axes.");
    }

    if (!jitter.isFinite()) {
        throw std::invalid_argument("The jitter of a camera must hold finite numbers of pixels.");
    }

    math::Mat4 result = makeProjection(size.x / size.y, depthRange, reversedDepth);

    // The plane reaches the projection in the space of the camera, where the camera sits at the origin and looks along negative z.
    if (obliquePlane) {
        const math::Vec3 normal = getOrientation().getInverse().rotate(obliquePlane->normal);
        const math::Plane3D local{normal, obliquePlane->distance - math::Vec3::dot(obliquePlane->normal, position)};
        result = result.getObliqueNearPlane(local, depthRange, reversedDepth);
    }

    // Each pixel of jitter moves the view by two pixels of the range from -1 to 1, scaled by w so it holds at every depth.
    if (!jitter.isZero()) {
        const float shiftX = 2.0F * jitter.x / size.x;
        const float shiftY = -2.0F * jitter.y / size.y;
        for (std::size_t column = 0; column < 4; ++column) {
            const float w = result.values[column * 4 + 3];
            result.values[column * 4] += shiftX * w;
            result.values[column * 4 + 1] += shiftY * w;
        }
    }

    return result;
}

math::Rect2D Camera3D::getViewArea(const math::Rect2D& destination) const {
    checkPart(viewport);
    return {destination.x + viewport.x * destination.width, destination.y + viewport.y * destination.height, viewport.width * destination.width, viewport.height * destination.height};
}

math::Vec3 Camera3D::project(math::Vec3 point, const math::Rect2D& destination) const {
    const math::Rect2D area = getViewArea(destination);
    const math::Vec3 local = getViewMatrix().apply(point);
    const math::Vec4 clip = getPlainProjection(area.width / area.height) * math::Vec4::fromVec3(local, 1.0F);
    const math::Vec2 device{clip.x / clip.w, clip.y / clip.w};
    return {area.x + (device.x + 1.0F) * 0.5F * area.width, area.y + (1.0F - device.y) * 0.5F * area.height, -local.z};
}

// A perspective scales the point of the near plane out to the depth along its line through the camera, and an orthographic view keeps it and moves it to the depth.
math::Vec3 Camera3D::unproject(math::Vec2 point, float depth, const math::Rect2D& destination) const {
    if (!std::isfinite(depth)) {
        throw std::invalid_argument("The depth of a point that a camera unprojects must be a finite number of meters.");
    }

    const math::Rect2D area = getViewArea(destination);
    const math::Mat4 inverse = getPlainProjection(area.width / area.height).getInverse();
    const math::Vec2 device = toDevice(point, area);
    const math::Vec3 onNear = inverse.apply({device.x, device.y, 0.0F});
    const math::Vec3 local = projection == Projection::Orthographic ? math::Vec3{onNear.x, onNear.y, -depth} : onNear * (depth / -onNear.z);
    return getWorldMatrix().apply(local);
}

math::Ray3D Camera3D::getRay(math::Vec2 point, const math::Rect2D& destination) const {
    const math::Rect2D area = getViewArea(destination);
    const math::Mat4 viewProjection = getPlainProjection(area.width / area.height) * getViewMatrix();
    return math::Ray3D::fromView(viewProjection, toDevice(point, area), math::Mat4::DepthRange::ZeroToOne, false);
}

// The rectangle spreads over the whole view, so the planes of that view are the planes through the edges of the rectangle.
math::Frustum3D Camera3D::getFrustum(const math::Rect2D& part, const math::Rect2D& destination) const {
    if (!(part.width > 0.0F && part.height > 0.0F)) {
        throw std::invalid_argument("The rectangle that a camera looks through needs a width and a height above 0.");
    }

    const math::Rect2D area = getViewArea(destination);
    const math::Vec2 low = toDevice({part.x, part.getBottom()}, area);
    const math::Vec2 high = toDevice({part.getRight(), part.y}, area);
    const math::Vec2 scale{2.0F / (high.x - low.x), 2.0F / (high.y - low.y)};
    const math::Vec2 middle = (low + high) * 0.5F;
    const math::Mat4 spread = math::Mat4::compose({-middle.x * scale.x, -middle.y * scale.y, 0.0F}, math::Quat{}, {scale.x, scale.y, 1.0F});
    return math::Frustum3D::fromMatrix(spread * getPlainProjection(area.width / area.height) * getViewMatrix(), math::Mat4::DepthRange::ZeroToOne);
}

void Camera3D::checkFieldOfView(float value) {
    if (!(value > 0.0F && value < math::Math::kPi)) {
        throw std::invalid_argument("The field of view of a camera must be an angle above 0 and below pi radians.");
    }
}

void Camera3D::checkOrthographicSize(float value) {
    if (!(std::isfinite(value) && value > 0.0F)) {
        throw std::invalid_argument("The orthographic size of a camera must be a finite number of meters above 0.");
    }
}

void Camera3D::checkWhitePoint(float value) {
    if (!(std::isfinite(value) && value >= 1.0F)) {
        throw std::invalid_argument("The white point of a camera must be a finite number of 1 or more.");
    }
}

void Camera3D::checkExposure(float value) {
    if (!(std::isfinite(value) && value > 0.0F)) {
        throw std::invalid_argument("The exposure of a camera must be a finite number above 0.");
    }
}

void Camera3D::checkPart(const math::Rect2D& value) {
    const bool valid = std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.width) && std::isfinite(value.height) && value.width > 0.0F && value.height > 0.0F;
    if (!valid) {
        throw std::invalid_argument("The viewport and the scissor of a camera must be rectangles of finite numbers with a width and a height above 0.");
    }
}

math::Mat4 Camera3D::getPlainProjection(float aspect) const {
    return makeProjection(aspect, math::Mat4::DepthRange::ZeroToOne, false);
}

math::Mat4 Camera3D::makeProjection(float aspect, math::Mat4::DepthRange depthRange, bool reversedDepth) const {
    if (projection == Projection::Screen) {
        screen.check();
        return makeScreenProjection(position, depthRange, reversedDepth);
    }

    if (projection == Projection::Perspective) {
        return math::Mat4::perspective({.fieldOfView = getVerticalFieldOfView(aspect), .aspect = aspect, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
    }

    if (projection == Projection::Orthographic) {
        checkOrthographicSize(orthographicSize);
        const float height = fovAxis == FovAxis::Vertical ? orthographicSize : orthographicSize / aspect;
        const float halfHeight = height * 0.5F;
        const float halfWidth = halfHeight * aspect;
        return math::Mat4::orthographic({.left = -halfWidth, .right = halfWidth, .bottom = -halfHeight, .top = halfHeight, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
    }

    return math::Mat4::asymmetricPerspective({.left = edges.left, .right = edges.right, .bottom = edges.bottom, .top = edges.top, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
}

// The edges of the view are the angles of the corners of the screen from the eye, measured along the axes of the screen at the distance of the eye from its plane.
math::Mat4 Camera3D::makeScreenProjection(math::Vec3 eye, math::Mat4::DepthRange depthRange, bool reversedDepth) const {
    const math::Mat3 axes = getOrientation().toMatrix();
    const math::Vec3 right = axes.getColumn(0);
    const math::Vec3 up = axes.getColumn(1);
    const math::Vec3 normal = axes.getColumn(2);
    const math::Vec3 toLowerLeft = screen.lowerLeft - eye;
    const float distance = -math::Vec3::dot(normal, toLowerLeft);
    if (!(distance > 0.0F)) {
        throw std::invalid_argument("The eye of a camera with a screen projection must stand in front of its screen.");
    }

    const float left = std::atan(math::Vec3::dot(right, toLowerLeft) / distance);
    const float rightEdge = std::atan(math::Vec3::dot(right, screen.lowerRight - eye) / distance);
    const float bottom = std::atan(math::Vec3::dot(up, toLowerLeft) / distance);
    const float top = std::atan(math::Vec3::dot(up, screen.upperLeft - eye) / distance);
    return math::Mat4::asymmetricPerspective({.left = left, .right = rightEdge, .bottom = bottom, .top = top, .nearPlane = nearPlane, .farPlane = farPlane, .depthRange = depthRange, .reversedDepth = reversedDepth});
}

math::Vec2 Camera3D::toDevice(math::Vec2 point, const math::Rect2D& area) {
    if (!(std::isfinite(point.x) && std::isfinite(point.y))) {
        throw std::invalid_argument("A point of the view of a camera must have finite coordinates.");
    }

    return {(point.x - area.x) / area.width * 2.0F - 1.0F, 1.0F - (point.y - area.y) / area.height * 2.0F};
}

} // namespace haylen::graphics3d
