#pragma once

#include "haylen/math/Color.hpp"

namespace haylen::platform {

struct ReturnOverlayStyle {
    math::Color panel = math::Color::fromHex(0x161925FFU);
    math::Color border = math::Color::fromHex(0x33394AFFU);
    math::Color text = math::Color::fromHex(0xECEEF4FFU);
    math::Color track = math::Color::fromHex(0x363A48FFU);
    math::Color progress = math::Color::fromHex(0xF5C26BFFU);
};

} // namespace haylen::platform
