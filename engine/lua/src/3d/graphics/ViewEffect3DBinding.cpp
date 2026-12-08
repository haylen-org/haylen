#include "3d/graphics/ViewEffect3DBinding.hpp"

#include <lua.hpp>

#include "3d/graphics/AmbientOcclusion3DBinding.hpp"
#include "3d/graphics/Bloom3DBinding.hpp"
#include "3d/graphics/CameraEffects3DBinding.hpp"
#include "3d/graphics/ContactShadows3DBinding.hpp"
#include "3d/graphics/Fxaa3DBinding.hpp"
#include "3d/graphics/LensFlares3DBinding.hpp"
#include "3d/graphics/LightShafts3DBinding.hpp"
#include "3d/graphics/ScreenGlobalIllumination3DBinding.hpp"
#include "3d/graphics/ScreenReflections3DBinding.hpp"
#include "3d/graphics/Smaa3DBinding.hpp"
#include "3d/graphics/TemporalAntialiasing3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"

namespace haylen::lua::graphics3d {

std::shared_ptr<haylen::graphics3d::ViewEffect3D> ViewEffect3DBinding::checkEffect(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::graphics3d::AmbientOcclusion3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::AmbientOcclusion3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::ContactShadows3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::ContactShadows3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::ScreenReflections3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::ScreenReflections3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::ScreenGlobalIllumination3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::ScreenGlobalIllumination3D>(L, index);
    }

    luaL_typeerror(L, index, "an effect of 3D views");
    return {};
}

std::shared_ptr<haylen::graphics3d::Antialiasing3D> ViewEffect3DBinding::checkAntialiasing(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::graphics3d::TemporalAntialiasing3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::TemporalAntialiasing3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::Fxaa3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::Fxaa3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::Smaa3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::Smaa3D>(L, index);
    }

    luaL_typeerror(L, index, "an antialiasing of 3D views");
    return {};
}

std::shared_ptr<haylen::graphics3d::PostEffect3D> ViewEffect3DBinding::checkPostEffect(lua_State* L, int index) {
    if (lua::Userdata::test<haylen::graphics3d::Bloom3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::Bloom3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::LensFlares3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::LensFlares3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::LightShafts3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::LightShafts3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::DepthOfField3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::DepthOfField3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::Lens3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::Lens3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::MotionBlur3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::MotionBlur3D>(L, index);
    }

    if (lua::Userdata::test<haylen::graphics3d::RadialBlur3D>(L, index) != nullptr) {
        return lua::Userdata::checkShared<haylen::graphics3d::RadialBlur3D>(L, index);
    }

    luaL_typeerror(L, index, "an effect of the lens of 3D views");
    return {};
}

haylen::graphics3d::Tier3D ViewEffect3DBinding::getTier(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::plugins::Graphics3DPlugin>().getRenderer().getTier();
}

const haylen::gpu::Device::Capabilities& ViewEffect3DBinding::getCapabilities(lua_State* L) {
    return lua::Runtime::getEngine(L).getGraphics().getGpu().getCapabilities();
}

void ViewEffect3DBinding::pushSupport(lua_State* L, const haylen::graphics3d::ViewEffect3D::Support& support) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, support.state);
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, support.reason);
    lua_setfield(L, -2, "reason");
}

} // namespace haylen::lua::graphics3d
