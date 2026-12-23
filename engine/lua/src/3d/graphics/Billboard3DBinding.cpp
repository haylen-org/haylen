#include "3d/graphics/Billboard3DBinding.hpp"

namespace haylen::lua::graphics3d {

void Billboard3DBinding::read(const lua::Options& fields, haylen::graphics3d::Billboard3D& billboard) {
    fields.read("billboard", billboard.mode);
    fields.read("screenSize", billboard.screenSize);
    fields.read("pixelsPerMeter", billboard.pixelsPerMeter);
    fields.read("depthTest", billboard.depthTest);
    fields.read("lit", billboard.lit);
    fields.read("toneMapped", billboard.toneMapped);
    fields.read("fog", billboard.fog);
    fields.read("renderOrder", billboard.renderOrder);
    fields.read("layers", billboard.layers);
    fields.read("castsShadows", billboard.castsShadows);
    fields.read("receivesShadows", billboard.receivesShadows);
    fields.read("visible", billboard.visible);
    fields.read("pickable", billboard.pickable);
}

} // namespace haylen::lua::graphics3d
