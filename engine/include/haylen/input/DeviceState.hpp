#pragma once

#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/input/ControlKind.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::input {

// The state of one device that a plugin added through `haylen.input.Devices`, with the controls of its description and their values in the frame and in the frame before it.
struct DeviceState {
    struct Control {
        std::string name;
        ControlKind kind = ControlKind::Button;
    };

    HaylenHandle id = 0;
    std::string layout;
    std::string name;
    std::vector<Control> controls{};
    std::vector<math::Vec4> values{};
    std::vector<math::Vec4> previousValues{};
};

} // namespace haylen::input
