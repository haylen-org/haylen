#include "3d/graphics/Graphics3DBinding.hpp"
#include "3d/graphics/FogVolume3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/AmbientOcclusion3DBinding.hpp"
#include "3d/graphics/Anchor3DBinding.hpp"
#include "3d/graphics/AntialiasingMaterial3DBinding.hpp"
#include "3d/graphics/AtlasModel3DBinding.hpp"
#include "3d/graphics/Behavior3DBinding.hpp"
#include "3d/graphics/BehaviorCall3DBinding.hpp"
#include "3d/graphics/Bloom3DBinding.hpp"
#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/CameraComponent3DBinding.hpp"
#include "3d/graphics/CameraControl3DBinding.hpp"
#include "3d/graphics/CameraEffects3DBinding.hpp"
#include "3d/graphics/Captions3DBinding.hpp"
#include "3d/graphics/ClipGroup3DBinding.hpp"
#include "3d/graphics/ContactShadows3DBinding.hpp"
#include "3d/graphics/DebugDraw3DBinding.hpp"
#include "3d/graphics/Decal3DBinding.hpp"
#include "3d/graphics/EffectMaterial3DBinding.hpp"
#include "3d/graphics/EnvironmentComponent3DBinding.hpp"
#include "3d/graphics/Fxaa3DBinding.hpp"
#include "3d/graphics/Gizmo3DBinding.hpp"
#include "3d/graphics/GuiPanel3DBinding.hpp"
#include "3d/graphics/LensFlares3DBinding.hpp"
#include "3d/graphics/LightProbeGrid3DBinding.hpp"
#include "3d/graphics/LightShafts3DBinding.hpp"
#include "3d/graphics/LightmapBake3DBinding.hpp"
#include "3d/graphics/Lines3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/MaterialGraph3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/MeshComponent3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/graphics/MeshPool3DBinding.hpp"
#include "3d/graphics/MeshTools3DBinding.hpp"
#include "3d/graphics/Model3DBinding.hpp"
#include "3d/graphics/ModelAtlas3DBinding.hpp"
#include "3d/graphics/ModelExport3DBinding.hpp"
#include "3d/graphics/ModelSounds3DBinding.hpp"
#include "3d/graphics/NodePicks3DBinding.hpp"
#include "3d/graphics/OccluderMesh3DBinding.hpp"
#include "3d/graphics/Parameters3DBinding.hpp"
#include "3d/graphics/PlanarCamera3DBinding.hpp"
#include "3d/graphics/PointCloud3DBinding.hpp"
#include "3d/graphics/PointCloudData3DBinding.hpp"
#include "3d/graphics/Pointer3DBinding.hpp"
#include "3d/graphics/Points3DBinding.hpp"
#include "3d/graphics/PostMaterial3DBinding.hpp"
#include "3d/graphics/Primitives3DBinding.hpp"
#include "3d/graphics/ReflectionProbe3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/ScreenGlobalIllumination3DBinding.hpp"
#include "3d/graphics/ScreenReflections3DBinding.hpp"
#include "3d/graphics/ScriptedPickSource3D.hpp"
#include "3d/graphics/Smaa3DBinding.hpp"
#include "3d/graphics/Splats3DBinding.hpp"
#include "3d/graphics/Sprite3DBinding.hpp"
#include "3d/graphics/StyleEffects3DBinding.hpp"
#include "3d/graphics/SvgExport3DBinding.hpp"
#include "3d/graphics/TemporalAntialiasing3DBinding.hpp"
#include "3d/graphics/Text3DBinding.hpp"
#include "3d/graphics/TextPath3DBinding.hpp"
#include "3d/graphics/VertexAnimation3DBinding.hpp"
#include "3d/graphics/VertexAnimationData3DBinding.hpp"
#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "3d/graphics/ViewGizmo3DBinding.hpp"
#include "3d/graphics/Visibility3DBinding.hpp"
#include "3d/graphics/Volume3DBinding.hpp"
#include "3d/graphics/VolumeData3DBinding.hpp"
#include "3d/graphics/VoxelGlobalIllumination3DBinding.hpp"
#include "3d/graphics/Water3DBinding.hpp"
#include "3d/graphics/XrControllers3DBinding.hpp"
#include "3d/graphics/XrHands3DBinding.hpp"
#include "3d/lighting/Environment3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "debug/DebugBinding.hpp"
#include "debug/PickRegistry.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/3d/graphics/Bend3D.hpp"
#include "haylen/3d/graphics/DepthConvention3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/ShieldHits3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/Ui.hpp"
#include "math/Curve3DBinding.hpp"
#include "runtime/Owners.hpp"
#include "xr/SessionBinding.hpp"

namespace haylen::lua::graphics3d {

haylen::graphics3d::Renderer3D::ViewOptions Graphics3DBinding::readViewOptions(lua_State* L, int index) {
    haylen::graphics3d::Renderer3D::ViewOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kViewFields, {}, [L, &options](std::string_view key) {
        if (key == "order") {
            lua::Table::readValue(L, key, options.order);
        } else if (key == "feedsWorld") {
            lua::Table::readValue(L, key, options.feedsWorld);
        } else {
            options.without = lua::Userdata::check<haylen::graphics3d::Material3D>(L, -1);
        }
    });
    // clang-format on
    return options;
}

int Graphics3DBinding::colorFormat(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getColorFormat());
    return 1;
}

int Graphics3DBinding::depthFormat(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getDepthFormat());
    return 1;
}

int Graphics3DBinding::depthConvention(lua_State* L) {
    const haylen::graphics3d::DepthConvention3D& convention = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getDepthConvention();
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, convention.depthRange);
    lua_setfield(L, -2, "depthRange");
    lua::Stack::push(L, convention.reversedDepth);
    lua_setfield(L, -2, "reversed");
    return 1;
}

int Graphics3DBinding::defaultSamples(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getDefaultSamples());
    return 1;
}

int Graphics3DBinding::capturing(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().isCapturing());
    return 1;
}

int Graphics3DBinding::settling(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().isSettling());
    return 1;
}

// The features of 3D that `graphics3d.features` of `haylen.json` lists, in the order of their names, or nil for an app without the key, which keeps every feature.
int Graphics3DBinding::features(lua_State* L) {
    const haylen::graphics3d::Features3D& declared = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getFeatures();
    if (!declared.isDeclared()) {
        lua_pushnil(L);
        return 1;
    }

    lua_newtable(L);
    lua_Integer place = 1;
    for (const std::string_view feature : haylen::graphics3d::Features3D::kFeatures) {
        if (declared.has(feature)) {
            lua_pushlstring(L, feature.data(), feature.size());
            lua_rawseti(L, -2, place++);
        }
    }

    return 1;
}

int Graphics3DBinding::surfaceShader(lua_State* L) {
    const auto name = lua::Stack::read<std::string_view>(L, 1);
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getShaders().getSurface(name));
    return 1;
}

int Graphics3DBinding::addShieldHit(lua_State* L) {
    haylen::graphics3d::Material3D& material = lua::Userdata::check<haylen::graphics3d::Material3D>(L, 1);
    haylen::graphics3d::ShieldHits3D::add(material, lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<float>(L, 3));
    return 0;
}

haylen::graphics3d::Wind3D Graphics3DBinding::readWind(lua_State* L, int index) {
    haylen::graphics3d::Wind3D wind;
    luaL_checktype(L, index, LUA_TTABLE);
    // clang-format off
    lua::Table::readFields(L, index, kWindFields, {}, [L, &wind](std::string_view key) {
        if (key == "direction") {
            lua::Table::readValue(L, key, wind.direction);
        } else if (key == "strength") {
            lua::Table::readValue(L, key, wind.strength);
        } else if (key == "frequency") {
            lua::Table::readValue(L, key, wind.frequency);
        } else if (key == "gustLength") {
            lua::Table::readValue(L, key, wind.gustLength);
        } else if (key == "gustStrength") {
            lua::Table::readValue(L, key, wind.gustStrength);
        } else if (key == "flutter") {
            lua::Table::readValue(L, key, wind.flutter);
        } else if (key == "phase") {
            lua::Table::readValue(L, key, wind.phase);
        } else {
            readBenders(L, wind);
        }
    });
    // clang-format on
    return wind;
}

// Reads the list of benders on top of the stack, each a table of its center and radius.
void Graphics3DBinding::readBenders(lua_State* L, haylen::graphics3d::Wind3D& wind) {
    lua::Table::requireType(L, "benders", LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    if (count > haylen::graphics3d::Wind3D::kMaxBenders) {
        throw std::invalid_argument(std::format("A wind takes at most {} benders, not {}.", haylen::graphics3d::Wind3D::kMaxBenders, count));
    }

    for (std::size_t place = 0; place < count; ++place) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(place + 1));
        lua::Table::requireItemType(L, "benders", static_cast<lua_Integer>(place + 1), LUA_TTABLE);
        haylen::graphics3d::Wind3D::Bender& bender = wind.benders[place];
        const lua::Options benderFields(L, -1, {kBenderFields});
        benderFields.read("center", bender.center);
        benderFields.read("radius", bender.radius);
        lua_pop(L, 1);
    }
}

int Graphics3DBinding::shiftWind(lua_State* L) {
    haylen::graphics3d::Wind3D wind = readWind(L, 1);
    wind.shiftOrigin(lua::Stack::read<haylen::math::DVec3>(L, 2));
    lua::Stack::push(L, wind.phase);
    lua_setfield(L, 1, "phase");
    if (lua_getfield(L, 1, "benders") != LUA_TTABLE) {
        return 0;
    }

    const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
    for (std::size_t place = 0; place < count; ++place) {
        lua_rawgeti(L, -1, static_cast<lua_Integer>(place + 1));
        lua::Stack::push(L, wind.benders[place].center);
        lua_setfield(L, -2, "center");
        lua_pop(L, 1);
    }

    return 0;
}

int Graphics3DBinding::setBend(lua_State* L) {
    haylen::graphics3d::Material3D& material = lua::Userdata::check<haylen::graphics3d::Material3D>(L, 1);
    const auto box = lua::Stack::read<haylen::math::Box3D>(L, 2);
    const haylen::math::Spline3D& curve = lua::Userdata::check<haylen::math::Spline3D>(L, 3);
    lua::Stack::push(L, haylen::graphics3d::Bend3D::write(material, box, curve, MeshTools3DBinding::readBend(L, 4, {})));
    return 1;
}

int Graphics3DBinding::setSceneWind(lua_State* L) {
    readWind(L, 1).writeTo(lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>());
    return 0;
}

int Graphics3DBinding::setFur(lua_State* L) {
    haylen::graphics3d::Material3D& material = lua::Userdata::check<haylen::graphics3d::Material3D>(L, 1);
    haylen::graphics3d::Fur3D fur;
    const lua::Options fields(L, 2, {kFurFields});
    fields.read("length", fur.length);
    fields.read("lengthVariation", fur.lengthVariation);
    fields.read("density", fur.density);
    fields.read("thickness", fur.thickness);
    fields.read("droop", fur.droop);
    fields.read("windInfluence", fur.windInfluence);
    fields.read("color", fur.color);
    fields.read("texture", fur.texture);
    fields.read("rootShade", fur.rootShade);
    fields.read("roughness", fur.roughness);
    fields.read("shadeVariation", fur.shadeVariation);
    fur.writeTo(material);
    return 0;
}

int Graphics3DBinding::newImpostorMesh(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, haylen::graphics3d::Mesh3D::create(lua::Runtime::getEngine(L).getGraphics(), haylen::graphics3d::Impostor3D::makeQuad(), {.contour = false}));
    return 1;
}

int Graphics3DBinding::setDebugView(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().setDebugView(lua::Converter<haylen::graphics3d::DebugView3D>::read(L, 1));
    return 0;
}

int Graphics3DBinding::debugView(lua_State* L) {
    lua::Converter<haylen::graphics3d::DebugView3D>::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getDebugView());
    return 1;
}

int Graphics3DBinding::quality(lua_State* L) {
    const haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushQuality(L, renderer.getQuality(), renderer.getLightBudget());
    pushAdaptive(L, renderer.getQuality().adaptive);
    lua_setfield(L, -2, "adaptive");
    return 1;
}

// The value `false` holds the quality, as `setQualityAsync` reads it.
void Graphics3DBinding::pushAdaptive(lua_State* L, const std::optional<haylen::graphics3d::Quality3D::Adaptive>& value) {
    if (!value) {
        lua_pushboolean(L, 0);
        return;
    }

    lua_createtable(L, 0, 8);
    lua::Stack::push(L, value->budget);
    lua_setfield(L, -2, "budget");
    lua::Stack::push(L, value->minimumScale);
    lua_setfield(L, -2, "minimumScale");
    lua::Stack::push(L, value->resolution);
    lua_setfield(L, -2, "resolution");
    lua::Stack::push(L, value->clouds);
    lua_setfield(L, -2, "clouds");
    lua::Stack::push(L, value->shadows);
    lua_setfield(L, -2, "shadows");
    lua::Stack::push(L, value->probes);
    lua_setfield(L, -2, "probes");
    lua::Stack::push(L, value->thermal);
    lua_setfield(L, -2, "thermal");
    lua::Stack::push(L, value->powerSaving);
    lua_setfield(L, -2, "powerSaving");
}

int Graphics3DBinding::qualityPreset(lua_State* L) {
    const auto preset = lua::Converter<haylen::graphics3d::Quality3D::Preset>::read(L, 1);
    pushQuality(L, haylen::graphics3d::Quality3D::getPreset(preset), lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getLightBudget());
    return 1;
}

// The table holds every value, with an empty name for no antialiasing and 0 for the samples that suit the device, so what `quality` returns gives the same quality back.
void Graphics3DBinding::pushQuality(lua_State* L, const haylen::graphics3d::Quality3D& value, std::uint32_t budget) {
    lua_createtable(L, 0, 11);
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, value.shadows.mapSize);
    lua_setfield(L, -2, "mapSize");
    lua::Stack::push(L, value.shadows.cascades);
    lua_setfield(L, -2, "cascades");
    lua::Stack::push(L, value.shadows.distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, value.shadows.filter);
    lua_setfield(L, -2, "filter");
    lua_setfield(L, -2, "shadows");

    lua::Stack::push(L, value.lights.value_or(budget));
    lua_setfield(L, -2, "lights");
    lua_createtable(L, 0, 1);
    lua::Stack::push(L, value.reflectionProbes.facesPerFrame);
    lua_setfield(L, -2, "facesPerFrame");
    lua_setfield(L, -2, "reflectionProbes");
    lua_createtable(L, 0, 1);
    lua::Stack::push(L, value.lightProbes.raysPerFrame);
    lua_setfield(L, -2, "raysPerFrame");
    lua_setfield(L, -2, "lightProbes");
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, value.voxels.resolution);
    lua_setfield(L, -2, "resolution");
    lua::Stack::push(L, value.voxels.blocksPerFrame);
    lua_setfield(L, -2, "blocksPerFrame");
    lua_setfield(L, -2, "voxels");

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, value.fog.resolution);
    lua_setfield(L, -2, "resolution");
    lua::Stack::push(L, value.fog.slices);
    lua_setfield(L, -2, "slices");
    lua_setfield(L, -2, "fog");

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, value.clouds.volumes);
    lua_setfield(L, -2, "volumes");
    lua::Stack::push(L, value.clouds.resolution);
    lua_setfield(L, -2, "resolution");
    lua::Stack::push(L, value.clouds.steps);
    lua_setfield(L, -2, "steps");
    lua::Stack::push(L, value.clouds.lightSteps);
    lua_setfield(L, -2, "lightSteps");
    lua_setfield(L, -2, "clouds");

    lua_createtable(L, 0, 1);
    lua::Stack::push(L, value.levels.trianglePixels);
    lua_setfield(L, -2, "trianglePixels");
    lua_setfield(L, -2, "levels");

    lua::Stack::push(L, value.antialiasing);
    lua_setfield(L, -2, "antialiasing");
    lua::Stack::push(L, value.samples);
    lua_setfield(L, -2, "samples");
    lua::Stack::push(L, value.resolutionScale);
    lua_setfield(L, -2, "resolutionScale");
}

// The owner and the cancellation stop a change that waits, which leaves the quality as it is, and so does another change, which takes its place.
int Graphics3DBinding::setQuality(lua_State* L) {
    const haylen::core::Json given = lua::JsonConverter::read(L, 1);
    static_cast<void>(lua::Options::find(L, 2, {lua::Promise::kTieOptions}));
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    const haylen::core::JsonReader reader = haylen::core::JsonReader::fromTable(given, "graphics3d.setQualityAsync");
    const auto value = haylen::graphics3d::Quality3D::read(reader, renderer.getQuality(), renderer.getLightBudget());

    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    renderer.setQuality(value, [promise](bool applied) {
        if (applied) {
            promise.resolve(haylen::core::Json());
            return;
        }

        promise.rejectHandled({.code = "cancelled", .message = "Another call of \"graphics3d.setQualityAsync\" took the place of this one before it took effect."});
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 2, "graphics3d.setQualityAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int Graphics3DBinding::qualityAdaptation(lua_State* L) {
    const std::optional<haylen::graphics3d::QualityAdaptation3D> adaptation = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getQualityAdaptation();
    if (!adaptation) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 8);
    lua::Stack::push(L, adaptation->step);
    lua_setfield(L, -2, "step");
    lua::Stack::push(L, adaptation->reason);
    lua_setfield(L, -2, "reason");
    lua::Stack::push(L, adaptation->resolutionScale);
    lua_setfield(L, -2, "resolutionScale");
    lua::Stack::push(L, adaptation->localShadowScale);
    lua_setfield(L, -2, "localShadowScale");
    lua::Stack::push(L, adaptation->sunShadowScale);
    lua_setfield(L, -2, "sunShadowScale");
    lua::Stack::push(L, adaptation->cloudStepScale);
    lua_setfield(L, -2, "cloudStepScale");
    lua::Stack::push(L, adaptation->facesPerFrame);
    lua_setfield(L, -2, "facesPerFrame");
    lua::Stack::push(L, adaptation->measured);
    lua_setfield(L, -2, "measured");
    return 1;
}

int Graphics3DBinding::tier(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getTier());
    return 1;
}

int Graphics3DBinding::capabilities(lua_State* L) {
    const haylen::graphics3d::Capabilities3D capabilities = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().getCapabilities();
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, capabilities.tier);
    lua_setfield(L, -2, "tier");
    lua_createtable(L, 0, static_cast<int>(capabilities.features.size()));
    for (const haylen::graphics3d::Capabilities3D::Feature& feature : capabilities.features) {
        lua::Stack::push(L, feature.kind);
        ViewEffect3DBinding::pushSupport(L, feature.support);
        lua_rawset(L, -3);
    }
    lua_setfield(L, -2, "features");

    pushEntries(L, capabilities.effects, "effects");
    pushEntries(L, capabilities.postEffects, "postEffects");
    pushEntries(L, capabilities.antialiasings, "antialiasings");
    return 1;
}

// Sets the field of the table on top of the stack to a table with the support of each entry under its name.
void Graphics3DBinding::pushEntries(lua_State* L, std::span<const haylen::graphics3d::Capabilities3D::Entry> entries, const char* field) {
    lua_createtable(L, 0, static_cast<int>(entries.size()));
    for (const haylen::graphics3d::Capabilities3D::Entry& entry : entries) {
        lua::Stack::push(L, entry.name);
        ViewEffect3DBinding::pushSupport(L, entry.support);
        lua_rawset(L, -3);
    }
    lua_setfield(L, -2, field);
}

// The light budget of the views, which the key `lights` of the `graphics3d` section of `haylen.json` sets.
int Graphics3DBinding::maxViewLights(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getLightBudget()));
    return 1;
}

// Returns what the views of the last frame drew with the pipelines that exist, the memory in bytes and, while the passes are timed, the time of each pass of the GPU.
int Graphics3DBinding::stats(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::graphics3d::Renderer3D& renderer = engine.getService<haylen::graphics3d::Renderer3D>();
    const haylen::graphics3d::Renderer3D::Stats& drawn = renderer.getStats();
    lua_createtable(L, 0, static_cast<int>(kStatsFields.size()) + 4);
    for (const auto& [name, field] : kStatsFields) {
        lua::Stack::push(L, drawn.*field);
        lua_setfield(L, -2, name);
    }

    std::vector<haylen::graphics::Device::Pool> pools;
    engine.getGraphics().readPools(pools);
    const auto pipelines = std::ranges::find(pools, "pipelines", &haylen::graphics::Device::Pool::name);
    lua::Stack::push(L, pipelines != pools.end() ? pipelines->used : 0);
    lua_setfield(L, -2, "pipelines");

    const haylen::graphics3d::Renderer3D::Memory memory = haylen::graphics3d::Renderer3D::readMemory();
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, memory.textures);
    lua_setfield(L, -2, "textures");
    lua::Stack::push(L, memory.targets);
    lua_setfield(L, -2, "targets");
    lua::Stack::push(L, memory.meshes);
    lua_setfield(L, -2, "meshes");
    lua_setfield(L, -2, "memory");

    if (const std::span<const gpu::Device::PassTime> passes = engine.getGraphics().getPassTimes(); !passes.empty()) {
        lua::debug::DebugBinding::pushPasses(L, passes);
        lua_setfield(L, -2, "gpuPasses");
    }

    pushDegradations(L, renderer.getDegradations());
    lua_setfield(L, -2, "degraded");

    return 1;
}

// What the frame drew with less than the app asked for as a list of tables, whose name is absent for the kinds without one.
void Graphics3DBinding::pushDegradations(lua_State* L, std::span<const haylen::graphics3d::Degradation3D> degradations) {
    lua_createtable(L, static_cast<int>(degradations.size()), 0);
    for (std::size_t index = 0; index < degradations.size(); ++index) {
        const haylen::graphics3d::Degradation3D& degradation = degradations[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, haylen::core::EnumNames<haylen::graphics3d::Degradation3D::Kind>::name(degradation.kind));
        lua_setfield(L, -2, "kind");
        if (!degradation.name.empty()) {
            lua::Stack::push(L, degradation.name);
            lua_setfield(L, -2, "name");
        }

        lua::Stack::push(L, degradation.reason);
        lua_setfield(L, -2, "reason");
        lua::Stack::push(L, degradation.count);
        lua_setfield(L, -2, "count");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// While a pick looks for its hit or follows a selection, the world tells the inspector and the sources of picks of scripts which Lua value the tags of its instances name.
int Graphics3DBinding::render(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    const haylen::graphics3d::Renderer3D::ViewOptions options = readViewOptions(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    if (renderer.isPicking()) {
        lua::debug::PickRegistry::remember(L, 1, haylen::debug::Picking::ownerOf(world.get()), &lua::Binding::native<&pickInstance>);
    }

    renderer.render(world, camera, options);
    return 0;
}

int Graphics3DBinding::pickInstance(lua_State* L) {
    const haylen::graphics3d::RenderWorld3D& world = *lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::MeshInstance3D instance = haylen::graphics3d::Renderer3D::getPickInstance({.item = static_cast<std::uint64_t>(lua_tointeger(L, 2))});
    if (!world.contains(instance)) {
        lua_pushnil(L);
        return 1;
    }

    const std::optional<haylen::nodes3d::Node3D> node = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().findNode(world, instance);
    if (node) {
        lua::Userdata::emplace<haylen::nodes3d::Node3D>(L, *node);
        return 1;
    }

    lua::Userdata::emplace<haylen::graphics3d::MeshInstance3D>(L, instance);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

// The subcameras stay in their list while the renderer reads them, and the renderer refuses an entry that is no camera and a list past the most subcameras, which reaches it with one entry past the most.
int Graphics3DBinding::renderGroup(lua_State* L) {
    using haylen::graphics3d::Camera3D;
    using haylen::graphics3d::Renderer3D;
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const Camera3D& group = lua::Userdata::check<Camera3D>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    const Renderer3D::ViewOptions options = readViewOptions(L, 4);
    std::array<const Camera3D*, Renderer3D::kMaxSubcameras + 1> subcameras{};
    const std::size_t count = std::min(static_cast<std::size_t>(lua_rawlen(L, 3)), subcameras.size());
    for (std::size_t index = 0; index < count; ++index) {
        lua_rawgeti(L, 3, static_cast<lua_Integer>(index + 1));
        subcameras[index] = lua::Userdata::test<Camera3D>(L, -1);
        lua_pop(L, 1);
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().renderGroup(world, group, std::span(subcameras.data(), count), options);
    return 0;
}

int Graphics3DBinding::renderSession(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 2);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 3);
    haylen::graphics3d::Renderer3D::SessionOptions options;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 4, kSessionFields, {}, [L, &options](std::string_view key) {
            if (key == "order") {
                lua::Table::readValue(L, key, options.order);
            } else if (key == "mirror") {
                lua::Table::readValue(L, key, options.mirror);
            } else if (key == "cameraImage") {
                lua::Table::readValue(L, key, options.cameraImage);
            } else if (key == "lightEstimate") {
                lua::Table::readValue(L, key, options.lightEstimate);
            } else {
                lua::Table::readValue(L, key, options.depthOcclusion);
            }
        });
        // clang-format on
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>().renderSession(world, session, camera, options);
    return 0;
}

// The capture settles its promise on the frame thread. It draws for a cancellation of its own, which the tie ends when the owner or the cancellation of the call ends first, so the renderer drops it and the tie rejects the promise.
int Graphics3DBinding::capture(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kCaptureFields, lua::Promise::kTieOptions});
    haylen::graphics3d::Renderer3D::CaptureOptions options;
    fields.read("width", options.width);
    fields.read("height", options.height);
    fields.read("tileSize", options.tileSize);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::graphics3d::Renderer3D>().capture(world, camera, options, [promise](haylen::core::Result<haylen::graphics3d::Renderer3D::Capture> drawn) {
        settleCapture(promise, std::move(drawn));
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graphics3d.captureAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// The panorama settles its promise on the frame thread and stops as a capture does.
int Graphics3DBinding::capturePanorama(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    haylen::graphics3d::Renderer3D::PanoramaOptions options;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kPanoramaFields, lua::Promise::kTieOptions});
        fields.read("layout", options.layout);
        fields.read("size", options.size);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::graphics3d::Renderer3D>().capturePanorama(world, camera, options, [promise](haylen::core::Result<haylen::graphics3d::Renderer3D::Capture> drawn) {
        settleCapture(promise, std::move(drawn));
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graphics3d.capturePanoramaAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// The sky settles its promise on the frame thread with the environment that holds it and stops as a capture does.
int Graphics3DBinding::captureSky(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    const haylen::lighting3d::Environment3D& environment = lua::Userdata::check<haylen::lighting3d::Environment3D>(L, 3);
    haylen::graphics3d::Renderer3D::SkyOptions options;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kSkyFields, lua::Promise::kTieOptions});
        fields.read("resolution", options.resolution);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::graphics3d::Renderer3D>().captureSky(world, camera, environment, options, [promise, environment](haylen::core::Result<void> captured) {
        if (!captured.isOk()) {
            promise.settle(std::move(captured));
            return;
        }

        promise.resolveWith([environment](lua_State* state) { lua::Userdata::emplace<haylen::lighting3d::Environment3D>(state, environment); });
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 4, "graphics3d.captureSkyAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// The bake settles its promise on the frame thread with the impostor and stops as a capture does.
int Graphics3DBinding::bakeImpostor(lua_State* L) {
    const haylen::graphics3d::Mesh3D& mesh = lua::Userdata::check<haylen::graphics3d::Mesh3D>(L, 1);
    std::vector<haylen::graphics3d::Material3D> materials = RenderWorld3DBinding::readMaterials(L, 2, "materials");
    haylen::graphics3d::Impostor3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kImpostorFields, lua::Promise::kTieOptions})) {
        fields->read("views", options.views);
        fields->read("viewSize", options.viewSize);
        fields->read("hemisphere", options.hemisphere);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::graphics3d::Renderer3D>().bakeImpostor(mesh, std::move(materials), options, [promise](haylen::core::Result<haylen::graphics3d::Impostor3D::Baked> baked) {
        promise.settle(std::move(baked), [](lua_State* state, const haylen::graphics3d::Impostor3D::Baked& impostor) {
            lua_createtable(state, 0, 2);
            lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(state, impostor.mesh);
            lua_setfield(state, -2, "mesh");
            lua::Userdata::emplace<haylen::graphics3d::Material3D>(state, impostor.material);
            lua_setfield(state, -2, "material");
        });
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graphics3d.bakeImpostorAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// The pick settles its promise on the frame thread and stops as a capture does. The surface names the world that the call took, so the promise keeps the value of that world.
int Graphics3DBinding::pick(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const auto& viewport = engine.getService<haylen::graphics::Viewport>();
    haylen::graphics3d::Renderer3D::PickOptions options{.point = {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)}, .destination = viewport.getVisibleRect()};
    bool throughUi = false;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 5, {kPickFields, lua::Promise::kTieOptions})) {
        fields->read("destination", options.destination);
        fields->read("layers", options.layers);
        fields->read("minAlpha", options.minAlpha);
        fields->read("throughUi", throughUi);
    }

    options.pixels = camera.getViewArea(options.destination).getSize() * viewport.getPixelsPerUnit();
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    const haylen::ui::Ui* const ui = throughUi ? nullptr : engine.findService<haylen::ui::Ui>();
    const bool covered = ui != nullptr && ui->isCovering(options.point);
    if (!covered) {
        const auto held = std::make_shared<lua::Reference>(L, 1);
        // clang-format off
        engine.getService<haylen::graphics3d::Renderer3D>().pick(world, camera, options, [promise, held](haylen::core::Result<std::optional<haylen::graphics3d::Renderer3D::Pick>> found) {
            settlePick(promise, held, std::move(found));
        }, cancellation->getLifetime());
        // clang-format on
    }

    promise.tie(L, 5, "graphics3d.pickAsync", [cancellation] { cancellation->end(); });
    if (covered) {
        promise.resolve(haylen::core::Json());
    }

    promise.push(L);
    return 1;
}

void Graphics3DBinding::settlePick(const lua::Promise& promise, const std::shared_ptr<lua::Reference>& world, haylen::core::Result<std::optional<haylen::graphics3d::Renderer3D::Pick>> found) {
    // clang-format off
    promise.settle(std::move(found), [world](lua_State* state, const std::optional<haylen::graphics3d::Renderer3D::Pick>& pick) {
        if (!pick) {
            lua_pushnil(state);
            return;
        }

        world->push(state);
        RenderWorld3DBinding::pushPick(state, *pick, lua_gettop(state));
        lua_remove(state, -2);
    });
    // clang-format on
}

// The preparation settles its promise on the frame thread once the pipelines are ready and stops as a capture does.
int Graphics3DBinding::prepare(lua_State* L) {
    const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world = lua::Userdata::checkShared<haylen::graphics3d::RenderWorld3D>(L, 1);
    const haylen::graphics3d::Camera3D& camera = lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2);
    static_cast<void>(lua::Options::find(L, 3, {lua::Promise::kTieOptions}));
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getService<haylen::graphics3d::Renderer3D>().prepareWorld(world, camera, [promise](haylen::core::Result<void> prepared) {
        promise.settle(std::move(prepared));
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "graphics3d.prepareAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// Every coroutine that awaits the promise reads the one image of the capture.
void Graphics3DBinding::settleCapture(const lua::Promise& promise, haylen::core::Result<haylen::graphics3d::Renderer3D::Capture> drawn) {
    if (!drawn.isOk()) {
        promise.reject(std::move(drawn).getFailure());
        return;
    }

    haylen::graphics3d::Renderer3D::Capture capture = std::move(drawn).getValue();
    const auto image = std::make_shared<haylen::graphics::Image>(std::move(capture.image));
    // clang-format off
    promise.resolveWith([image, tiles = capture.tiles, changes = std::move(capture.changes)](lua_State* state) {
        lua_createtable(state, 0, 3);
        lua::Userdata::emplace<haylen::graphics::Image>(state, image);
        lua_setfield(state, -2, "image");
        lua_pushinteger(state, tiles);
        lua_setfield(state, -2, "tiles");
        lua_createtable(state, static_cast<int>(changes.size()), 0);
        for (std::size_t index = 0; index < changes.size(); ++index) {
            lua::Stack::push(state, changes[index]);
            lua_rawseti(state, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(state, -2, "changes");
    });
    // clang-format on
}

int Graphics3DBinding::addEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::shared_ptr<haylen::graphics3d::ViewEffect3D> effect = ViewEffect3DBinding::checkEffect(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addEffect(std::move(name), std::move(effect), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addAntialiasing(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::shared_ptr<haylen::graphics3d::Antialiasing3D> antialiasing = ViewEffect3DBinding::checkAntialiasing(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addAntialiasing(std::move(name), std::move(antialiasing), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addPostEffect(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    std::shared_ptr<haylen::graphics3d::PostEffect3D> effect = lua::PostEffects3D::check(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addPostEffect(std::move(name), std::move(effect), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addToneMapping(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    haylen::graphics::Shader shader = lua::Stack::read<haylen::graphics::Shader>(L, 2);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addToneMapping(std::move(name), std::move(shader), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addPass(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kPassFields});
    haylen::graphics3d::Renderer3D::PassOptions options;
    lua_getfield(L, 2, "material");
    const haylen::graphics3d::Material3D* material = lua::Userdata::test<haylen::graphics3d::Material3D>(L, -1);
    if (material == nullptr) {
        throw std::runtime_error(std::format("The option \"material\" of the pass \"{}\" is not a material. Make materials with \"graphics3d.newMaterial\".", name));
    }

    options.material = *material;
    lua_pop(L, 1);
    fields.read("point", options.point);
    fields.read("layers", options.layers);
    fields.read("tags", options.tags);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addPass(std::move(name), std::move(options), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::bounds(lua_State* L) {
    const haylen::nodes3d::Node3D& node = lua::Userdata::check<haylen::nodes3d::Node3D>(L, 1);
    if (const std::optional<haylen::math::Box3D> box = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getBounds(node)) {
        lua::Stack::push(L, *box);
    } else {
        lua_pushnil(L);
    }

    return 1;
}

int Graphics3DBinding::addDebugDrawer(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const int owner = pushOwner(L, 3);
    haylen::graphics3d::Renderer3D::DebugDrawer drawer = DebugDraw3DBinding::makeDrawer(L, 2, owner);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addDebugDrawer(std::move(name), std::move(drawer), getLifetime(L, owner)));
    return 1;
}

int Graphics3DBinding::addPickSource(lua_State* L) {
    std::string name = lua::Stack::read<std::string>(L, 1);
    const int owner = pushOwner(L, 3);
    auto source = std::make_shared<const ScriptedPickSource3D>(L, 2, owner, name);
    haylen::graphics3d::Renderer3D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Renderer3D>();
    pushConnection(L, owner, renderer.addPickSource(std::move(name), std::move(source), getLifetime(L, owner)));
    return 1;
}

// The options at the index name the owner, or the default owner takes its place, which is pushed and whose index returns, or 0 when there is none.
int Graphics3DBinding::pushOwner(lua_State* L, int index) {
    return lua::Owners::pushOwner(L, lua::Options::find(L, index, {kConnectionFields}));
}

haylen::core::Lifetime Graphics3DBinding::getLifetime(lua_State* L, int owner) {
    return owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
}

void Graphics3DBinding::pushConnection(lua_State* L, int owner, haylen::core::Connection connection) {
    lua::Owners::pushConnection(L, owner, std::move(connection));
}

// A script that requires the module is about to use 3D, so the shader packages of 3D start reading while it loads, before its first view, in an engine whose plugins keep the 3D graphics plugin.
int Graphics3DBinding::open(lua_State* L) {
    if (const haylen::graphics3d::Graphics3DPlugin* plugin = lua::Runtime::getEngine(L).findService<haylen::graphics3d::Graphics3DPlugin>()) {
        plugin->getShaders().preload();
    }

    const auto functions = std::to_array<luaL_Reg>({{"addAntialiasing", &lua::Binding::native<&addAntialiasing>}, {"addBehaviorOperation", &lua::Binding::native<&Behavior3DBinding::addOperation>}, {"addDebugDrawer", &lua::Binding::native<&addDebugDrawer>}, {"addEffect", &lua::Binding::native<&addEffect>}, {"addPass", &lua::Binding::native<&addPass>}, {"addPickSource", &lua::Binding::native<&addPickSource>}, {"addPostEffect", &lua::Binding::native<&addPostEffect>}, {"addShieldHit", &lua::Binding::native<&addShieldHit>}, {"addToneMapping", &lua::Binding::native<&addToneMapping>}, {"attributes", &lua::Binding::native<&MeshComponent3DBinding::getAttributes>}, {"bakeImpostorAsync", &lua::Binding::native<&bakeImpostor>}, {"bakeLightmapAsync", &lua::Binding::native<&LightmapBake3DBinding::bakeAsync>}, {"bakeVertexAnimationAsync", &lua::Binding::native<&VertexAnimationData3DBinding::bakeAsync>}, {"batch", &lua::Binding::native<&MeshComponent3DBinding::getBatch>}, {"behavior", &lua::Binding::native<&Behavior3DBinding::create>}, {"bounds", &lua::Binding::native<&bounds>}, {"camera", &lua::Binding::native<&CameraComponent3DBinding::getCamera>}, {"capabilities", &lua::Binding::native<&capabilities>}, {"captureAsync", &lua::Binding::native<&capture>}, {"capturePanoramaAsync", &lua::Binding::native<&capturePanorama>}, {"captureSkyAsync", &lua::Binding::native<&captureSky>}, {"capturing", &lua::Binding::native<&capturing>}, {"clearBatch", &lua::Binding::native<&MeshComponent3DBinding::clearBatch>}, {"colorFormat", &lua::Binding::native<&colorFormat>}, {"debugView", &lua::Binding::native<&debugView>}, {"decodeVertexAnimation", &lua::Binding::native<&VertexAnimationData3DBinding::decode>}, {"defaultSamples", &lua::Binding::native<&defaultSamples>}, {"depthConvention", &lua::Binding::native<&depthConvention>}, {"depthFormat", &lua::Binding::native<&depthFormat>}, {"encodeModelAsync", &lua::Binding::native<&ModelExport3DBinding::encodeAsync>}, {"encodeSvgAsync", &lua::Binding::native<&SvgExport3DBinding::encodeAsync>}, {"environment", &lua::Binding::native<&EnvironmentComponent3DBinding::getEnvironment>}, {"features", &lua::Binding::native<&features>}, {"framing", &lua::Binding::native<&CameraControl3DBinding::framing>}, {"framingDistance", &lua::Binding::native<&CameraControl3DBinding::framingDistance>}, {"guiPanel", &lua::Binding::native<&GuiPanel3DBinding::guiPanel>}, {"hoverNode", &lua::Binding::native<&Behavior3DBinding::hoverNode>}, {"materialVariant", &lua::Binding::native<&Model3DBinding::getMaterialVariant>}, {"maxPoints", &lua::Binding::native<&PointCloud3DBinding::getMaxPoints>}, {"maxViewLights", &lua::Binding::native<&maxViewLights>}, {"modelSounds", &lua::Binding::native<&Model3DBinding::getModelSounds>}, {"modelVideos", &lua::Binding::native<&Model3DBinding::getModelVideos>}, {"morphWeights", &lua::Binding::native<&MeshComponent3DBinding::getMorphWeights>}, {"newAfterimage", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Afterimage3D>>}, {"newAmbientOcclusion", &lua::Binding::native<&AmbientOcclusion3DBinding::create>}, {"newAnchor", &lua::Binding::native<&Anchor3DBinding::create>}, {"newAscii", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Ascii3D>>}, {"newAntialiasingMaterial", &lua::Binding::native<&AntialiasingMaterial3DBinding::create>}, {"newBloom", &lua::Binding::native<&Bloom3DBinding::create>}, {"newBlur", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Blur3D>>}, {"newCamera", &lua::Binding::native<&Camera3DBinding::create>}, {"newCameraControl", &lua::Binding::native<&CameraControl3DBinding::createNamed>}, {"newCameraShake", &lua::Binding::native<&CameraControl3DBinding::createShake>}, {"newCameraTransition", &lua::Binding::native<&CameraControl3DBinding::createTransition>}, {"newColorLook", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::ColorLook3D>>}, {"newColorVision", &lua::Binding::native<&CameraEffects3DBinding::createColorVision>}, {"newContactShadows", &lua::Binding::native<&ContactShadows3DBinding::create>}, {"newCrt", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Crt3D>>}, {"newDepthOfField", &lua::Binding::native<&CameraEffects3DBinding::createDepthOfField>}, {"newEdgeLines", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::EdgeLines3D>>}, {"newEffectMaterial", &lua::Binding::native<&EffectMaterial3DBinding::create>}, {"newEyeDome", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::EyeDome3D>>}, {"newFlashReduction", &lua::Binding::native<&CameraEffects3DBinding::createFlashReduction>}, {"newFlyControl", &lua::Binding::native<&CameraControl3DBinding::createFly>}, {"newFollowControl", &lua::Binding::native<&CameraControl3DBinding::createFollow>}, {"newFxaa", &lua::Binding::native<&Fxaa3DBinding::create>}, {"newGizmo", &lua::Binding::native<&Gizmo3DBinding::create>}, {"newGlitch", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Glitch3D>>}, {"newHalftone", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Halftone3D>>}, {"newImpostorMesh", &lua::Binding::native<&newImpostorMesh>}, {"newLens", &lua::Binding::native<&CameraEffects3DBinding::createLens>}, {"newLensFlares", &lua::Binding::native<&LensFlares3DBinding::create>}, {"newLightShafts", &lua::Binding::native<&LightShafts3DBinding::create>}, {"newMapTexture", &lua::Binding::native<&Material3DBinding::createMapTexture>}, {"newMaterial", &lua::Binding::native<&Material3DBinding::create>}, {"newMaterialGraph", &lua::Binding::native<&MaterialGraph3DBinding::create>}, {"newMesh", &lua::Binding::native<&Mesh3DBinding::create>}, {"newMeshAsync", &lua::Binding::native<&Mesh3DBinding::createAsync>}, {"newMeshData", &lua::Binding::native<&MeshData3DBinding::create>}, {"newMeshPool", &lua::Binding::native<&MeshPool3DBinding::create>}, {"newMirror", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Mirror3D>>}, {"newModelAtlas", &lua::Binding::native<&ModelAtlas3DBinding::create>}, {"newModel", &lua::Binding::native<&Model3DBinding::create>}, {"newModelAsync", &lua::Binding::native<&Model3DBinding::createAsync>}, {"newMotionBlur", &lua::Binding::native<&CameraEffects3DBinding::createMotionBlur>}, {"newOccluderMesh", &lua::Binding::native<&OccluderMesh3DBinding::create>}, {"newOrbitControl", &lua::Binding::native<&CameraControl3DBinding::createOrbit>}, {"newPixelation", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Pixelation3D>>}, {"newPostMaterial", &lua::Binding::native<&PostMaterial3DBinding::create>}, {"newPointCloudData", &lua::Binding::native<&PointCloudData3DBinding::create>}, {"newPointCloudDataAsync", &lua::Binding::native<&PointCloudData3DBinding::createAsync>}, {"newPosterize", &lua::Binding::native<&StyleEffects3DBinding::create<haylen::graphics3d::Posterize3D>>}, {"newRadialBlur", &lua::Binding::native<&CameraEffects3DBinding::createRadialBlur>}, {"newRailControl", &lua::Binding::native<&CameraControl3DBinding::createRail>}, {"newScreenGlobalIllumination", &lua::Binding::native<&ScreenGlobalIllumination3DBinding::create>}, {"newScreenReflections", &lua::Binding::native<&ScreenReflections3DBinding::create>}, {"newSmaa", &lua::Binding::native<&Smaa3DBinding::create>}, {"newSplats", &lua::Binding::native<&Splats3DBinding::create>}, {"newTemporalAntialiasing", &lua::Binding::native<&TemporalAntialiasing3DBinding::create>}, {"newTextPath", &lua::Binding::native<&TextPath3DBinding::create>}, {"newVertexAnimation", &lua::Binding::native<&VertexAnimation3DBinding::create>}, {"newVertexAnimationData", &lua::Binding::native<&VertexAnimationData3DBinding::create>}, {"newVertexAnimationDataAsync", &lua::Binding::native<&VertexAnimationData3DBinding::createAsync>}, {"newViewGizmo", &lua::Binding::native<&ViewGizmo3DBinding::create>}, {"newVolumeData", &lua::Binding::native<&VolumeData3DBinding::create>}, {"newVolumeDataAsync", &lua::Binding::native<&VolumeData3DBinding::createAsync>}, {"newVoxelGlobalIllumination", &lua::Binding::native<&VoxelGlobalIllumination3DBinding::create>}, {"newXrControllers", &lua::Binding::native<&XrControllers3DBinding::create>}, {"newXrHands", &lua::Binding::native<&XrHands3DBinding::create>}, {"outline", &lua::Binding::native<&MeshComponent3DBinding::getOutline>}, {"parameters", &lua::Binding::native<&Parameters3DBinding::getParameters>}, {"pickAsync", &lua::Binding::native<&pick>}, {"pointer", &lua::Binding::native<&Pointer3DBinding::create>}, {"prepareAsync", &lua::Binding::native<&prepare>}, {"quality", &lua::Binding::native<&quality>}, {"qualityAdaptation", &lua::Binding::native<&qualityAdaptation>}, {"qualityPreset", &lua::Binding::native<&qualityPreset>}, {"reflect", &lua::Binding::native<&PlanarCamera3DBinding::reflect>}, {"refract", &lua::Binding::native<&PlanarCamera3DBinding::refract>}, {"refreshLightProbeGrid", &lua::Binding::native<&LightProbeGrid3DBinding::refreshLightProbeGrid>}, {"refreshReflectionProbe", &lua::Binding::native<&ReflectionProbe3DBinding::refreshReflectionProbe>}, {"removeParameters", &lua::Binding::native<&Parameters3DBinding::removeParameters>}, {"render", &lua::Binding::native<&render>}, {"renderGroup", &lua::Binding::native<&renderGroup>}, {"renderSession", &lua::Binding::native<&renderSession>}, {"renderWorld", &lua::Binding::native<&RenderWorld3DBinding::renderWorld>}, {"selectNode", &lua::Binding::native<&Behavior3DBinding::selectNode>}, {"setAttributes", &lua::Binding::native<&MeshComponent3DBinding::setAttributes>}, {"setBatch", &lua::Binding::native<&MeshComponent3DBinding::setBatch>}, {"setBend", &lua::Binding::native<&setBend>}, {"setCamera", &lua::Binding::native<&CameraComponent3DBinding::setCamera>}, {"setClipCap", &lua::Binding::native<&ClipGroup3DBinding::setClipCap>}, {"setDebugView", &lua::Binding::native<&setDebugView>}, {"setDecal", &lua::Binding::native<&Decal3DBinding::setDecal>}, {"setEnvironment", &lua::Binding::native<&EnvironmentComponent3DBinding::setEnvironment>}, {"setFogVolume", &lua::Binding::native<&FogVolume3DBinding::setFogVolume>}, {"setFont", &lua::Binding::native<&Text3DBinding::setComponentFont>}, {"setFur", &lua::Binding::native<&setFur>}, {"setLineData", &lua::Binding::native<&Lines3DBinding::setComponentData>}, {"setMaterialVariant", &lua::Binding::native<&Model3DBinding::setMaterialVariant>}, {"setMaxPoints", &lua::Binding::native<&PointCloud3DBinding::setMaxPoints>}, {"setMesh", &lua::Binding::native<&MeshComponent3DBinding::setMesh>}, {"setMorphWeights", &lua::Binding::native<&MeshComponent3DBinding::setMorphWeights>}, {"setOutline", &lua::Binding::native<&MeshComponent3DBinding::setOutline>}, {"setParameters", &lua::Binding::native<&Parameters3DBinding::setParameters>}, {"setPointCloudData", &lua::Binding::native<&PointCloud3DBinding::setComponentData>}, {"setPointData", &lua::Binding::native<&Points3DBinding::setComponentData>}, {"setQualityAsync", &lua::Binding::native<&setQuality>}, {"setLightProbeGrid", &lua::Binding::native<&LightProbeGrid3DBinding::setLightProbeGrid>}, {"setReflectionProbe", &lua::Binding::native<&ReflectionProbe3DBinding::setReflectionProbe>}, {"setSceneWind", &lua::Binding::native<&setSceneWind>}, {"setSplats", &lua::Binding::native<&Splats3DBinding::setSplats>}, {"setTexture", &lua::Binding::native<&Sprite3DBinding::setTexture>}, {"setVolumeData", &lua::Binding::native<&Volume3DBinding::setComponentData>}, {"settling", &lua::Binding::native<&settling>}, {"shiftWind", &lua::Binding::native<&shiftWind>}, {"splats", &lua::Binding::native<&Splats3DBinding::getSplats>}, {"stats", &lua::Binding::native<&stats>}, {"surfaceShader", &lua::Binding::native<&surfaceShader>}, {"throughPortal", &lua::Binding::native<&PlanarCamera3DBinding::throughPortal>}, {"tier", &lua::Binding::native<&tier>}, {"visibility", &lua::Binding::native<&Visibility3DBinding::create>}, {"writeModelAsync", &lua::Binding::native<&ModelExport3DBinding::writeAsync>}, {"writeSvgAsync", &lua::Binding::native<&SvgExport3DBinding::writeAsync>}, {nullptr, nullptr}});
    lua::Binding::newModule(L, functions.data());
    Primitives3DBinding::push(L);
    lua_setfield(L, -2, "primitives");
    MeshTools3DBinding::push(L);
    lua_setfield(L, -2, "meshTools");
    if (haylen::graphics3d::Renderer3D* renderer = lua::Runtime::getEngine(L).findService<haylen::graphics3d::Renderer3D>()) {
        DebugDraw3DBinding::push(L, *renderer);
        lua_setfield(L, -2, "debugDraw");
    }

    return 1;
}

void Graphics3DBinding::install(lua_State* L) {
    AmbientOcclusion3DBinding::install(L);
    Anchor3DBinding::install(L);
    Gizmo3DBinding::install(L);
    ViewGizmo3DBinding::install(L);
    XrControllers3DBinding::install(L);
    XrHands3DBinding::install(L);
    DebugDraw3DBinding::install(L);
    ContactShadows3DBinding::install(L);
    ScreenReflections3DBinding::install(L);
    ScreenGlobalIllumination3DBinding::install(L);
    VoxelGlobalIllumination3DBinding::install(L);
    TemporalAntialiasing3DBinding::install(L);
    Behavior3DBinding::install(L);
    BehaviorCall3DBinding::install(L);
    Pointer3DBinding::install(L);
    Visibility3DBinding::install(L);
    Bloom3DBinding::install(L);
    PostMaterial3DBinding::install(L);
    AntialiasingMaterial3DBinding::install(L);
    EffectMaterial3DBinding::install(L);
    LensFlares3DBinding::install(L);
    LightShafts3DBinding::install(L);
    Fxaa3DBinding::install(L);
    Smaa3DBinding::install(L);
    MeshPool3DBinding::install(L);
    OccluderMesh3DBinding::install(L);
    Splats3DBinding::install(L);
    Camera3DBinding::install(L);
    CameraControl3DBinding::install(L);
    CameraEffects3DBinding::install(L);
    StyleEffects3DBinding::install(L);
    Material3DBinding::install(L);
    MaterialGraph3DBinding::install(L);
    MeshData3DBinding::install(L);
    MeshTools3DBinding::install(L);
    Mesh3DBinding::install(L);
    Model3DBinding::install(L);
    ModelSounds3DBinding::install(L);
    ModelAtlas3DBinding::install(L);
    AtlasModel3DBinding::install(L);
    RenderWorld3DBinding::install(L);
    NodePicks3DBinding::install(L);
    VertexAnimationData3DBinding::install(L);
    VertexAnimation3DBinding::install(L);
    Sprite3DBinding::install(L);
    Lines3DBinding::install(L);
    Water3DBinding::install(L);
    VolumeData3DBinding::install(L);
    Volume3DBinding::install(L);
    PointCloudData3DBinding::install(L);
    PointCloud3DBinding::install(L);
    Points3DBinding::install(L);
    GuiPanel3DBinding::install(L);
    Captions3DBinding::install(L);
    TextPath3DBinding::install(L);
    Text3DBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::graphics3d
