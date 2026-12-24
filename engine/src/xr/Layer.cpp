#include "haylen/xr/Layer.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/xr/Session.hpp"

namespace haylen::xr {

void Layer::setShape(const Shape& value) {
    if (session == nullptr) {
        throw std::logic_error("The XR layer was removed, so it takes no shape.");
    }

    check(value);
    if (value.kind != shape.kind || value.layout != shape.layout || value.space != shape.space || value.pixelWidth != shape.pixelWidth || value.pixelHeight != shape.pixelHeight) {
        throw std::invalid_argument("An XR layer keeps its kind, its layout, its space and the size of its image. Add another layer to change them.");
    }

    const Shape exact = toExact(value);
    session->updateLayer(*this, exact);
    shape = exact;
}

const graphics::RenderTarget& Layer::getTarget() const {
    if (shape.kind == Kind::Cube) {
        throw std::logic_error("A cube layer has an image for each of its six faces. Draw them through \"faceTarget\".");
    }

    return targets.front();
}

const graphics::RenderTarget& Layer::getFaceTarget(std::size_t face) const {
    if (shape.kind != Kind::Cube) {
        throw std::logic_error("Only a cube layer has faces. Draw the other layers through \"target\".");
    }

    if (face >= kFaces) {
        throw std::out_of_range("A cube layer has six faces.");
    }

    return targets[face];
}

void Layer::remove() noexcept {
    if (session != nullptr) {
        session->removeLayer(*this);
    }
}

Layer::Shape Layer::getDefaultShape(Kind kind, SessionClient::Space space) noexcept {
    Shape shape{.kind = kind, .layout = Layout::Mono, .space = space, .pose = {.position = {}, .orientation = math::Quat::identity()}};
    shape.width = 1.0F;
    shape.height = 1.0F;
    shape.radius = kind == Kind::Cylinder ? 2.0F : 0.0F;
    shape.centralAngle = math::Math::kPi / 4.0F;
    shape.aspectRatio = 2.0F;
    shape.centralHorizontalAngle = math::Math::kTau;
    shape.upperVerticalAngle = math::Math::kHalfPi;
    shape.lowerVerticalAngle = -math::Math::kHalfPi;
    shape.pixelWidth = 1024;
    shape.pixelHeight = 1024;
    return shape;
}

Layer::Shape Layer::toExact(Shape value) noexcept {
    value.centralAngle = math::AngleLimit::fullTurn().toExact(value.centralAngle);
    value.centralHorizontalAngle = math::AngleLimit::fullTurn().toExact(value.centralHorizontalAngle);
    value.upperVerticalAngle = math::AngleLimit::quarterTurn().toExact(value.upperVerticalAngle);
    value.lowerVerticalAngle = math::AngleLimit::quarterTurn().toExact(value.lowerVerticalAngle);
    return value;
}

void Layer::check(const Shape& value) {
    const auto finite = [](float number) { return std::isfinite(number); };
    const SessionClient::Pose& pose = value.pose;
    if (!finite(pose.position.x) || !finite(pose.position.y) || !finite(pose.position.z) || !(std::abs(pose.orientation.getLength() - 1.0F) < 1e-3F)) {
        throw std::invalid_argument("The pose of an XR layer needs a finite position and a normalized orientation.");
    }

    if (value.pixelWidth < 1 || value.pixelHeight < 1) {
        throw std::invalid_argument("The image of an XR layer needs at least one pixel on each side.");
    }

    if (value.layout == Layout::SideBySide && value.pixelWidth % 2 != 0) {
        throw std::invalid_argument("The image of an XR layer of the layout \"sideBySide\" needs an even width, half for each eye.");
    }

    if (value.layout == Layout::TopAndBottom && value.pixelHeight % 2 != 0) {
        throw std::invalid_argument("The image of an XR layer of the layout \"topAndBottom\" needs an even height, half for each eye.");
    }

    constexpr math::AngleLimit kQuarterTurn = math::AngleLimit::quarterTurn();
    constexpr math::AngleLimit kFullTurn = math::AngleLimit::fullTurn();
    switch (value.kind) {
    case Kind::Quad:
        if (!(value.width > 0.0F && finite(value.width) && value.height > 0.0F && finite(value.height))) {
            throw std::invalid_argument("A quad layer needs a width and a height above 0 meters.");
        }
        return;
    case Kind::Cylinder:
        if (!(value.radius > 0.0F && finite(value.radius) && value.centralAngle > 0.0F && kFullTurn.holds(value.centralAngle) && value.aspectRatio > 0.0F && finite(value.aspectRatio))) {
            throw std::invalid_argument("A cylinder layer needs a radius above 0 meters, a central angle above 0 and at most a turn and an aspect ratio above 0.");
        }
        return;
    case Kind::Equirect:
        if (!(value.radius >= 0.0F && finite(value.radius) && value.centralHorizontalAngle > 0.0F && kFullTurn.holds(value.centralHorizontalAngle))) {
            throw std::invalid_argument("An equirect layer needs a radius of 0 or more meters and a central horizontal angle above 0 and at most a turn.");
        }

        if (!kQuarterTurn.holdsEitherWay(value.lowerVerticalAngle) || !kQuarterTurn.holdsEitherWay(value.upperVerticalAngle) || value.lowerVerticalAngle >= value.upperVerticalAngle) {
            throw std::invalid_argument("An equirect layer needs a lower vertical angle below its upper one, both from straight down to straight up.");
        }
        return;
    case Kind::Cube:
        if (value.layout != Layout::Mono || value.pixelWidth != value.pixelHeight) {
            throw std::invalid_argument("A cube layer takes the layout \"mono\" and square faces.");
        }
        return;
    }
}

} // namespace haylen::xr
