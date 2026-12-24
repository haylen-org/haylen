#include "3d/graphics/ContractEffectImages3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics3d {

EffectImages3DClient::Image ContractEffectImages3D::get(std::string_view name, const EffectImages3DClient::Shape& shape) {
    const EffectImages3D::Shape wanted = check(name, shape);
    const EffectImages3D::Image image = core::ContractError::asInvalidResult([this, name, &wanted] { return images.get(name, wanted); });
    return {.image = image.image.id, .filled = image.filled};
}

EffectImages3DClient::Turns ContractEffectImages3D::getTurns(std::string_view name, const EffectImages3DClient::Shape& shape) {
    const EffectImages3D::Shape wanted = check(name, shape);
    const EffectImages3D::Turns turns = core::ContractError::asInvalidResult([this, name, &wanted] { return images.getTurns(name, wanted); });
    return {.current = turns.current.id, .previous = turns.previous.id, .filled = turns.filled};
}

EffectImages3DClient::Image ContractEffectImages3D::getLast(std::string_view name, const EffectImages3DClient::Shape& shape) {
    const EffectImages3D::Image image = images.getLast(name, check(name, shape));
    return {.image = image.image.id, .filled = image.filled};
}

EffectImages3D::Shape ContractEffectImages3D::check(std::string_view name, const EffectImages3DClient::Shape& shape) const {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An image of an effect of 3D views needs a name, such as \"history\".");
    }

    const auto most = static_cast<std::uint32_t>(capabilities.maxImageSize);
    if (std::min(shape.width, shape.height) == 0 || std::max(shape.width, shape.height) > most) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The image \"{}\" of an effect of 3D views is {} by {} pixels, and each side must be from 1 to {} pixels on this device.", name, shape.width, shape.height, most));
    }

    if (shape.eyes < 1 || shape.eyes > static_cast<std::uint32_t>(gpu::Device::kMultiviewViews)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The image \"{}\" of an effect of 3D views asks for {} eyes, and a view has 1 or 2.", name, shape.eyes));
    }

    const auto format = core::ContractEnums::convert<gpu::Device::PixelFormat>(shape.format, "pixel format");
    if (!capabilities.getFormat(format).render) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The image \"{}\" of an effect of 3D views asks for the format \"{}\", which this device does not draw into.", name, core::EnumNames<gpu::Device::PixelFormat>::name(format)));
    }

    return {.width = static_cast<int>(shape.width), .height = static_cast<int>(shape.height), .eyes = static_cast<int>(shape.eyes), .format = format};
}

} // namespace haylen::graphics3d
