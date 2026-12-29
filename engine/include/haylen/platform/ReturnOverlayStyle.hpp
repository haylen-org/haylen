#pragma once

#include "haylen/math/Color.hpp"

namespace haylen::platform {

struct ReturnOverlayStyle {
    math::Color panel = math::Color::fromHex(0xFF161925U);
    math::Color border = math::Color::fromHex(0xFF33394AU);
    math::Color text = math::Color::fromHex(0xFFECEEF4U);
    math::Color track = math::Color::fromHex(0xFF363A48U);
    math::Color progress = math::Color::fromHex(0xFFF5C26BU);
};

} // namespace haylen::platform
