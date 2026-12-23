#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/lua/Converter.hpp"
#include "haylen/lua/OpenTable.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/math/EasingCurve.hpp"

namespace haylen::lua {

// Counts accept one integer or a `{min, max}` pair, and push as a pair.
template <> struct Converter<haylen::particles3d::EmitterConfig3D::CountRange> {
    static void push(lua_State* L, haylen::particles3d::EmitterConfig3D::CountRange value);
    static haylen::particles3d::EmitterConfig3D::CountRange read(lua_State* L, int index);
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// The options of emitters and trails of 3D as Lua tables, whose keys are those of a `.particles3d` file. A key that a table leaves out keeps its value, in the tables inside it too, the value `false` takes an option away that is off by default, and a list replaces the whole list.
class ParticleOptions3D final {
  public:
    using Config = haylen::particles3d::EmitterConfig3D;
    using TrailOptions = haylen::particles3d::Trail3D::Options;

    // Applies the table on top of the configuration, where `extra` names the keys that belong to another reader of the same table.
    [[nodiscard]] static Config readConfig(lua_State* L, int index, Config config, lua::Table::FieldNames extra = {});
    static void pushConfig(lua_State* L, const Config& config);

    [[nodiscard]] static TrailOptions readTrail(lua_State* L, int index, TrailOptions options);
    static void pushTrail(lua_State* L, const TrailOptions& options);

  private:
    using Observer = Config::Observer;

    static constexpr auto kConfigFields = std::make_tuple(std::pair{"texture", &Config::texture}, std::pair{"frames", &Config::frames}, std::pair{"frameGrid", &Config::frameGrid}, std::pair{"frameMode", &Config::frameMode}, std::pair{"frameRate", &Config::frameRate}, std::pair{"rate", &Config::rate}, std::pair{"rateOverDistance", &Config::rateOverDistance}, std::pair{"bursts", &Config::bursts}, std::pair{"delay", &Config::delay}, std::pair{"cycle", &Config::cycle}, std::pair{"duration", &Config::duration}, std::pair{"prewarm", &Config::prewarm}, std::pair{"maxParticles", &Config::maxParticles}, std::pair{"simulation", &Config::simulation}, std::pair{"lifetime", &Config::lifetime}, std::pair{"speed", &Config::speed}, std::pair{"speedCurve", &Config::speedCurve}, std::pair{"direction", &Config::direction}, std::pair{"directionMode", &Config::directionMode}, std::pair{"spread", &Config::spread}, std::pair{"inheritVelocity", &Config::inheritVelocity}, std::pair{"gravity", &Config::gravity}, std::pair{"radialAcceleration", &Config::radialAcceleration}, std::pair{"tangentialAcceleration", &Config::tangentialAcceleration}, std::pair{"damping", &Config::damping}, std::pair{"turbulence", &Config::turbulence}, std::pair{"attractors", &Config::attractors}, std::pair{"collision", &Config::collision}, std::pair{"bounds", &Config::bounds}, std::pair{"boundsMode", &Config::boundsMode}, std::pair{"startSize", &Config::startSize}, std::pair{"endSize", &Config::endSize}, std::pair{"endSizeScale", &Config::endSizeScale}, std::pair{"sizeCurve", &Config::sizeCurve}, std::pair{"aspect", &Config::aspect}, std::pair{"stretch", &Config::stretch}, std::pair{"rotation", &Config::rotation}, std::pair{"rotationStep", &Config::rotationStep}, std::pair{"spin", &Config::spin}, std::pair{"spinCurve", &Config::spinCurve}, std::pair{"rotationAxis", &Config::rotationAxis}, std::pair{"colors", &Config::colors}, std::pair{"colorTimes", &Config::colorTimes}, std::pair{"colorBlend", &Config::colorBlend}, std::pair{"tints", &Config::tints}, std::pair{"tintMode", &Config::tintMode}, std::pair{"shape", &Config::shape}, std::pair{"shapeSize", &Config::shapeSize}, std::pair{"shapeRotation", &Config::shapeRotation}, std::pair{"shapeThickness", &Config::shapeThickness}, std::pair{"shapeSurface", &Config::shapeSurface}, std::pair{"shapeMesh", &Config::shapeMesh}, std::pair{"localSpace", &Config::localSpace}, std::pair{"particleOrder", &Config::particleOrder}, std::pair{"subEmitters", &Config::subEmitters}, std::pair{"modules", &Config::modules}, std::pair{"observers", &Config::observers}, std::pair{"trail", &Config::trail}, std::pair{"light", &Config::light}, std::pair{"particleLights", &Config::particleLights}, std::pair{"facing", &Config::facing}, std::pair{"mesh", &Config::mesh}, std::pair{"materials", &Config::materials}, std::pair{"blend", &Config::blend}, std::pair{"lit", &Config::lit}, std::pair{"softDistance", &Config::softDistance}, std::pair{"renderOrder", &Config::renderOrder}, std::pair{"layers", &Config::layers}, std::pair{"castsShadows", &Config::castsShadows}, std::pair{"receivesShadows", &Config::receivesShadows});
    static constexpr auto kBurstFields = std::make_tuple(std::pair{"time", &Config::Burst::time}, std::pair{"count", &Config::Burst::count}, std::pair{"cycles", &Config::Burst::cycles}, std::pair{"interval", &Config::Burst::interval}, std::pair{"probability", &Config::Burst::probability});
    static constexpr auto kGridFields = std::make_tuple(std::pair{"columns", &Config::FrameGrid::columns}, std::pair{"rows", &Config::FrameGrid::rows}, std::pair{"count", &Config::FrameGrid::count});
    static constexpr auto kTurbulenceFields = std::make_tuple(std::pair{"strength", &Config::Turbulence::strength}, std::pair{"frequency", &Config::Turbulence::frequency}, std::pair{"speed", &Config::Turbulence::speed});
    static constexpr auto kAttractorFields = std::make_tuple(std::pair{"position", &Config::Attractor::position}, std::pair{"strength", &Config::Attractor::strength}, std::pair{"radius", &Config::Attractor::radius}, std::pair{"killRadius", &Config::Attractor::killRadius}, std::pair{"space", &Config::Attractor::space});
    static constexpr auto kCollisionFields = std::make_tuple(std::pair{"type", &Config::Collision::type}, std::pair{"y", &Config::Collision::y}, std::pair{"area", &Config::Collision::area}, std::pair{"bounce", &Config::Collision::bounce}, std::pair{"friction", &Config::Collision::friction}, std::pair{"result", &Config::Collision::result}, std::pair{"lifeLoss", &Config::Collision::lifeLoss}, std::pair{"sizeScale", &Config::Collision::sizeScale}, std::pair{"thickness", &Config::Collision::thickness});
    static constexpr auto kTrailFields = std::make_tuple(std::pair{"length", &Config::ParticleTrail::length}, std::pair{"lifetime", &Config::ParticleTrail::lifetime}, std::pair{"widthStart", &Config::ParticleTrail::widthStart}, std::pair{"widthEnd", &Config::ParticleTrail::widthEnd}, std::pair{"colors", &Config::ParticleTrail::colors}, std::pair{"texture", &Config::ParticleTrail::texture});
    static constexpr auto kFlickerFields = std::make_tuple(std::pair{"speed", &Config::Light::Flicker::speed}, std::pair{"amount", &Config::Light::Flicker::amount});
    static constexpr auto kLightFields = std::make_tuple(std::pair{"offset", &Config::Light::offset}, std::pair{"radius", &Config::Light::radius}, std::pair{"color", &Config::Light::color}, std::pair{"intensity", &Config::Light::intensity}, std::pair{"flicker", &Config::Light::flicker}, std::pair{"fade", &Config::Light::fade});
    static constexpr auto kParticleLightFields = std::make_tuple(std::pair{"radius", &Config::ParticleLights::radius}, std::pair{"intensity", &Config::ParticleLights::intensity}, std::pair{"max", &Config::ParticleLights::max});
    static constexpr auto kSubEmitterFields = std::make_tuple(std::pair{"trigger", &Config::SubEmitter::trigger}, std::pair{"count", &Config::SubEmitter::count}, std::pair{"rate", &Config::SubEmitter::rate}, std::pair{"probability", &Config::SubEmitter::probability}, std::pair{"inheritVelocity", &Config::SubEmitter::inheritVelocity}, std::pair{"inheritColor", &Config::SubEmitter::inheritColor});
    static constexpr auto kObserverFields = std::make_tuple(std::pair{"name", &Observer::name}, std::pair{"condition", &Observer::condition}, std::pair{"above", &Observer::above}, std::pair{"below", &Observer::below}, std::pair{"action", &Observer::action});
    static constexpr auto kEmissionFields = std::make_tuple(std::pair{"count", &Observer::Emission::count}, std::pair{"inheritVelocity", &Observer::Emission::inheritVelocity}, std::pair{"inheritColor", &Observer::Emission::inheritColor});
    static constexpr auto kChangeFields = std::make_tuple(std::pair{"rate", &Observer::Change::rate}, std::pair{"gravity", &Observer::Change::gravity}, std::pair{"damping", &Observer::Change::damping}, std::pair{"turbulence", &Observer::Change::turbulence}, std::pair{"emitting", &Observer::Change::emitting});
    static constexpr auto kSoundFields = std::make_tuple(std::pair{"sound", &Observer::Sound::sound}, std::pair{"bus", &Observer::Sound::bus}, std::pair{"volume", &Observer::Sound::volume}, std::pair{"pitch", &Observer::Sound::pitch}, std::pair{"pitchVariation", &Observer::Sound::pitchVariation}, std::pair{"voices", &Observer::Sound::voices});
    static constexpr auto kTrailOptionFields = std::make_tuple(std::pair{"lifetime", &TrailOptions::lifetime}, std::pair{"minDistance", &TrailOptions::minDistance}, std::pair{"maxPoints", &TrailOptions::maxPoints}, std::pair{"widthStart", &TrailOptions::widthStart}, std::pair{"widthEnd", &TrailOptions::widthEnd}, std::pair{"widthCurve", &TrailOptions::widthCurve}, std::pair{"colors", &TrailOptions::colors}, std::pair{"colorTimes", &TrailOptions::colorTimes}, std::pair{"texture", &TrailOptions::texture}, std::pair{"textureMode", &TrailOptions::textureMode}, std::pair{"tileLength", &TrailOptions::tileLength}, std::pair{"facing", &TrailOptions::facing}, std::pair{"alignment", &TrailOptions::alignment}, std::pair{"blend", &TrailOptions::blend}, std::pair{"lit", &TrailOptions::lit}, std::pair{"softDistance", &TrailOptions::softDistance}, std::pair{"renderOrder", &TrailOptions::renderOrder}, std::pair{"layers", &TrailOptions::layers});

    static constexpr std::array<std::string_view, 2> kChildFields{"effect", "overrides"};
    static constexpr std::array<std::string_view, 1> kChangeField{"change"};

    // The list of the keys of a table with fields of its own, or none for any other value.
    template <typename T> [[nodiscard]] static constexpr auto getFields() noexcept {
        if constexpr (std::is_same_v<T, Config>) {
            return kConfigFields;
        } else if constexpr (std::is_same_v<T, TrailOptions>) {
            return kTrailOptionFields;
        } else if constexpr (std::is_same_v<T, Config::Burst>) {
            return kBurstFields;
        } else if constexpr (std::is_same_v<T, Config::FrameGrid>) {
            return kGridFields;
        } else if constexpr (std::is_same_v<T, Config::Turbulence>) {
            return kTurbulenceFields;
        } else if constexpr (std::is_same_v<T, Config::Attractor>) {
            return kAttractorFields;
        } else if constexpr (std::is_same_v<T, Config::Collision>) {
            return kCollisionFields;
        } else if constexpr (std::is_same_v<T, Config::ParticleTrail>) {
            return kTrailFields;
        } else if constexpr (std::is_same_v<T, Config::Light::Flicker>) {
            return kFlickerFields;
        } else if constexpr (std::is_same_v<T, Config::Light>) {
            return kLightFields;
        } else if constexpr (std::is_same_v<T, Config::ParticleLights>) {
            return kParticleLightFields;
        } else if constexpr (std::is_same_v<T, Config::SubEmitter>) {
            return kSubEmitterFields;
        } else if constexpr (std::is_same_v<T, Observer>) {
            return kObserverFields;
        } else if constexpr (std::is_same_v<T, Observer::Emission>) {
            return kEmissionFields;
        } else if constexpr (std::is_same_v<T, Observer::Change>) {
            return kChangeFields;
        } else if constexpr (std::is_same_v<T, Observer::Sound>) {
            return kSoundFields;
        } else {
            return std::tuple<>();
        }
    }

    template <typename T> static constexpr bool kHasFields = std::tuple_size_v<decltype(getFields<T>())> != 0;

    template <typename T> [[nodiscard]] static constexpr auto getNames() noexcept {
        const auto name = [](const auto&... field) { return std::array<std::string_view, sizeof...(field)>{field.first...}; };
        return std::apply(name, getFields<T>());
    }

    // The names of the keys, which the readers of tables hold views of.
    template <typename T> static constexpr auto kNames = getNames<T>();

    // Reads the keys of `T` that the table at the index holds, where other readers read those that `extra` names.
    template <typename T> static void readFields(lua_State* L, int index, T& target, const lua::OpenTable& open, std::initializer_list<lua::Table::FieldNames> extra = {});

    // Reads the value on top of the stack into the option of the name.
    template <typename T> static void readValue(lua_State* L, std::string_view name, T& target, const lua::OpenTable& open);
    template <typename T> static void readValue(lua_State* L, std::string_view name, std::optional<T>& target, const lua::OpenTable& open);
    template <typename T> static void readValue(lua_State* L, std::string_view name, std::vector<T>& target, const lua::OpenTable& open);
    static void readValue(lua_State* L, std::string_view name, haylen::math::EasingCurve& target, const lua::OpenTable& open);
    static void readValue(lua_State* L, std::string_view name, haylen::graphics3d::Mesh3D& target, const lua::OpenTable& open);

    // Reads an item of a list, which is the table on top of the stack.
    template <typename T> static void readItem(lua_State* L, T& target, const lua::OpenTable& open);
    static void readItem(lua_State* L, Config::SubEmitter& target, const lua::OpenTable& open);
    static void readItem(lua_State* L, Observer& target, const lua::OpenTable& open);

    // Reads the names of the modules of plugins and finds each one in the registry of the engine.
    static void readModules(lua_State* L, std::vector<Config::Module>& modules);

    // Reads the option of the name from the table at the index, which has to hold it.
    template <typename T> static void readRequired(lua_State* L, int table, const char* name, std::string_view subject, T& target);

    // Reads the emitter that `effect` names, a `ParticleEffect3D` or an options table, with the `overrides` on top of it. The subject starts the sentence of a mistake.
    [[nodiscard]] static std::shared_ptr<Config> readChild(lua_State* L, int table, std::string_view subject, const lua::OpenTable& open);

    template <typename T> static void pushFields(lua_State* L, const T& value);
    template <typename T> static void pushValue(lua_State* L, const T& value);
    template <typename T> static void pushValue(lua_State* L, const std::optional<T>& value);
    template <typename T> static void pushValue(lua_State* L, const std::vector<T>& values);
    static void pushValue(lua_State* L, const haylen::graphics::Texture& value);
    static void pushValue(lua_State* L, const haylen::graphics3d::Mesh3D& value);
    static void pushValue(lua_State* L, const Config::FrameGrid& value);
    static void pushValue(lua_State* L, const Config::Module& value);
    static void pushValue(lua_State* L, const Config::SubEmitter& value);
    static void pushValue(lua_State* L, const Observer& value);

    // Sets the fields of `T` on the table on top of the stack.
    template <typename T> static void setFields(lua_State* L, const T& value);
};

} // namespace haylen::lua::particles3d
