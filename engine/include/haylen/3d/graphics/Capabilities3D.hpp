#pragma once

#include <string>
#include <vector>

#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"

namespace haylen::graphics3d {

// What the 3D renderer does on its device, before a view draws anything: its tier, each feature that depends on the device, under the kind that a view counts among its degradations when it draws the feature with less, and the effects of the screen, the effects of the lens and the methods of antialiasing that cameras name, those of plugins included. It describes the views of cameras that name no color format and no count of samples.
struct Capabilities3D {
    using Support = ViewEffect3D::Support;

    struct Feature {
        Degradation3D::Kind kind = Degradation3D::Kind::ColorFormat;
        Support support;
    };

    // An effect or an antialiasing under the name that a camera gives it.
    struct Entry {
        std::string name;
        Support support;
    };

    Tier3D tier = Tier3D::Portable;
    std::vector<Feature> features;
    std::vector<Entry> effects;
    std::vector<Entry> postEffects;
    std::vector<Entry> antialiasings;
};

} // namespace haylen::graphics3d
