#include "core/TweenBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <random>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/ScriptedMotion.hpp"
#include "core/ScriptedScene.hpp"
#include "core/ScriptedTrack.hpp"
#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/InterpolatorRegistry.hpp"
#include "haylen/core/MotionRegistry.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/NativeProperty.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "haylen/lua/ValueError.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/tweens/TweenClient.hpp"
#include "haylen/tweens/TweenObject.hpp"
#include "modules/TweenModule.hpp"

namespace haylen::lua {

template <> struct Type<haylen::core::Tween> {
    static constexpr const char* kName = "haylen.Tween";
    using Storage = std::shared_ptr<haylen::core::Tween>;
};

template <> struct Type<haylen::core::Timeline> {
    static constexpr const char* kName = "haylen.Timeline";
    using Storage = std::shared_ptr<haylen::core::Timeline>;
};

} // namespace haylen::lua

namespace haylen::lua::core {

std::shared_ptr<haylen::core::Tween> TweenBinding::check(lua_State* L, int index) {
    if (auto* tween = static_cast<std::shared_ptr<haylen::core::Tween>*>(luaL_testudata(L, index, lua::Type<haylen::core::Tween>::kName)); tween != nullptr && *tween) {
        return *tween;
    }

    if (auto* timeline = static_cast<std::shared_ptr<haylen::core::Timeline>*>(luaL_testudata(L, index, lua::Type<haylen::core::Timeline>::kName)); timeline != nullptr && *timeline) {
        return *timeline;
    }

    lua::ValueCheck::failType(L, index, "haylen.Tween");
    return nullptr;
}

haylen::core::Timeline& TweenBinding::checkTimeline(lua_State* L, int index) {
    return lua::Userdata::check<haylen::core::Timeline>(L, index);
}

void TweenBinding::pushHandle(lua_State* L, const std::shared_ptr<haylen::core::Tween>& tween) {
    if (auto timeline = std::dynamic_pointer_cast<haylen::core::Timeline>(tween)) {
        lua::Userdata::emplace<haylen::core::Timeline>(L, std::move(timeline));
        return;
    }

    lua::Userdata::emplace<haylen::core::Tween>(L, tween);
}

void TweenBinding::call(const lua::Owners::Function& function, lua_State* main) {
    if (function.push(main)) {
        lua::Runtime::protectedCall(main, 0, 0);
    }
}

// Callbacks of a tween with an owner are held through the owner, so a callback that refers to the owner never keeps it alive.
void TweenBinding::readCallbacks(lua_State* L, int options, int owner, haylen::core::Tween::Callbacks& callbacks) {
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    const auto read = [L, options, owner](const char* name) -> std::shared_ptr<lua::Owners::Function> {
        if (lua_getfield(L, options, name) == LUA_TNIL) {
            lua_pop(L, 1);
            return nullptr;
        }

        if (!lua_isfunction(L, -1)) {
            throw std::runtime_error(std::format("The tween option \"{}\" must be a function.", name));
        }

        auto function = std::make_shared<lua::Owners::Function>(L, -1, owner);
        lua_pop(L, 1);
        return function;
    };
    // clang-format on

    if (auto function = read("onStart")) {
        callbacks.start = [function, main] { call(*function, main); };
    }

    if (auto function = read("onUpdate")) {
        callbacks.update = [function, main](float progress) { call(*function, main, progress); };
    }

    if (auto function = read("onLoop")) {
        callbacks.loop = [function, main](int loop) { call(*function, main, loop); };
    }

    if (auto function = read("onStep")) {
        callbacks.step = [function, main](int step) { call(*function, main, step + 1); };
    }

    if (auto function = read("onComplete")) {
        callbacks.complete = [function, main] { call(*function, main); };
    }

    if (auto function = read("onCancel")) {
        callbacks.cancel = [function, main] { call(*function, main); };
    }
}

void TweenBinding::configure(lua_State* L, const std::optional<lua::Options>& fields, int options, int owner, haylen::core::Tween& tween) {
    if (!fields) {
        return;
    }

    double delay = tween.getDelay();
    int repeatCount = tween.getRepeatCount();
    haylen::tweens::LoopMode loop = tween.getLoopMode();
    float repeatDelay = tween.getRepeatDelay();
    float timeScale = tween.getTimeScale();
    haylen::core::ProcessMode processMode = tween.getProcessMode();
    haylen::core::MotionReduction motionReduction = tween.getMotionReduction();
    haylen::core::Tween::TimeSource timeSource = tween.getTimeSource();
    bool autoRemove = tween.isAutoRemove();
    std::string tag;
    fields->read("delay", delay);
    fields->read("repeatCount", repeatCount);
    fields->read("loopMode", loop);
    fields->read("repeatDelay", repeatDelay);
    fields->read("timeScale", timeScale);
    fields->read("processMode", processMode);
    fields->read("reducedMotion", motionReduction);
    fields->read("timeSource", timeSource);
    fields->read("autoRemove", autoRemove);
    fields->read("tag", tag);

    tween.setDelay(delay);
    tween.setRepeatCount(repeatCount);
    tween.setLoopMode(loop);
    tween.setRepeatDelay(repeatDelay);
    tween.setTimeScale(timeScale);
    tween.setProcessMode(processMode);
    tween.setMotionReduction(motionReduction);
    tween.setTimeSource(timeSource);
    tween.setAutoRemove(autoRemove);
    tween.setTag(std::move(tag));
    readCallbacks(L, options, owner, tween.getCallbacks());
}

// A tween that inherits its process mode follows the one of its owner, and the module follows every tween that scripts play, so `tween.cancelTarget` reaches it whichever service plays it.
void TweenBinding::start(lua_State* L, const std::shared_ptr<haylen::core::Tween>& tween, const std::shared_ptr<haylen::core::PropertyTween>& property, const std::optional<lua::Options>& fields, int owner) {
    bool overwrite = false;
    bool paused = false;
    if (fields) {
        fields->read("paused", paused);
        if (property) {
            fields->read("overwrite", overwrite);
        }
    }

    if (tween->getProcessMode() == haylen::core::ProcessMode::Inherit && owner != 0) {
        tween->setParentMode(lua::core::ScriptedScene::followOwnerMode(L, owner));
    }

    if (owner != 0) {
        tween->setOwner(lua::Owners::getLifetime(L, owner));
    }

    const haylen::tweens::TweensClient tweens = getClient(L);
    const haylen::tweens::TweenClient lent = property ? haylen::tweens::TweenObject::lend(property) : haylen::tweens::TweenObject::lend(tween);
    const HaylenHandle handle = tweens.play(lent);
    if (overwrite) {
        tweens.overwrite(handle);
    }

    lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<lua::modules::TweenModule>().keep(tween);
    if (owner != 0) {
        lua::Owners::add(L, owner, tween->getConnection());
    }

    if (paused) {
        tween->pause();
    }

    pushHandle(L, tween);
    lua::Owners::hold(L, owner);
}

haylen::tweens::TweensClient TweenBinding::getClient(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::tweens::TweensClient>();
}

std::shared_ptr<haylen::core::PropertyTween> TweenBinding::createTween(lua_State* L, float length, const std::optional<lua::Options>& fields, int options, int owner) {
    bool speedBased = false;
    if (fields) {
        fields->read("speedBased", speedBased);
    }

    auto tween = std::make_shared<haylen::core::PropertyTween>(length, speedBased);
    configure(L, fields, options, owner, *tween);

    if (options != 0) {
        tween->setEase(readEase(L, options, owner));
    }

    return tween;
}

// An easing function is held through the owner of the tween, like its callbacks, so a function that refers to the owner never keeps it alive.
haylen::math::EasingCurve TweenBinding::readEase(lua_State* L, int options, int owner) {
    haylen::math::EasingCurve ease;
    if (lua_getfield(L, options, "ease") == LUA_TFUNCTION) {
        ease = lua::Converter<haylen::math::EasingCurve>::readFunction(L, -1, owner);
    } else if (!lua_isnil(L, -1)) {
        lua::Table::readValue(L, "ease", ease);
    }

    lua_pop(L, 1);
    return ease;
}

bool TweenBinding::isListed(lua_State* L, int options, const char* list, std::string_view name) {
    if (options == 0) {
        return false;
    }

    if (lua_getfield(L, options, list) == LUA_TNIL) {
        lua_pop(L, 1);
        return false;
    }

    if (!lua_istable(L, -1)) {
        throw std::runtime_error(std::format("The tween option \"{}\" must be a list of field names.", list));
    }

    bool found = false;
    const auto length = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer index = 1; index <= length && !found; ++index) {
        lua_rawgeti(L, -1, index);
        found = lua_type(L, -1) == LUA_TSTRING && name == lua_tostring(L, -1);
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    return found;
}

haylen::core::VariantMath::Interpolation TweenBinding::getInterpolation(lua_State* L, const std::optional<lua::Options>& fields, int options, std::string_view name, haylen::core::Variant::Kind kind) {
    if (kind == haylen::core::Variant::Kind::Number && isListed(L, options, "angles", name)) {
        return haylen::core::VariantMath::Interpolation::Angle;
    }

    if (kind == haylen::core::Variant::Kind::Number && isListed(L, options, "integers", name)) {
        return haylen::core::VariantMath::Interpolation::Integer;
    }

    if (kind == haylen::core::Variant::Kind::Color && fields) {
        ColorSpace space = ColorSpace::Rgb;
        fields->read("colorSpace", space);
        return space == ColorSpace::Hsv ? haylen::core::VariantMath::Interpolation::Hsv : haylen::core::VariantMath::Interpolation::Linear;
    }

    return haylen::core::VariantMath::Interpolation::Linear;
}

// The interpolator and the motion that the options name blend every value of the tween in place of the blend of its kind, the motion with the parameters of `motionParameters`.
void TweenBinding::applyShape(lua_State* L, const std::optional<lua::Options>& fields, haylen::core::TweenProperty& property) {
    if (!fields) {
        return;
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    std::optional<std::string> interpolator;
    fields->read("interpolator", interpolator);
    if (interpolator) {
        property.setInterpolator(engine.getService<haylen::core::InterpolatorRegistry>().resolve(*interpolator));
    }

    std::optional<std::string> motion;
    fields->read("motion", motion);
    haylen::core::Variant parameters;
    if (fields->push("motionParameters")) {
        parameters = lua::VariantConverter::read(L, -1);
        lua_pop(L, 1);
    }

    if (!motion) {
        if (!parameters.isNil()) {
            throw std::runtime_error("The tween option \"motionParameters\" needs the option \"motion\" that names the motion it configures.");
        }

        return;
    }

    property.setMotion(engine.getService<haylen::core::MotionRegistry>().make(*motion, parameters));
}

std::optional<std::vector<TweenBinding::NativeField>> TweenBinding::findNativeFields(lua_State* L, int target, const std::vector<std::string>& names) {
    if (lua_type(L, target) != LUA_TUSERDATA) {
        return std::nullopt;
    }

    std::vector<NativeField> fields;
    for (const std::string& name : names) {
        const std::size_t dot = name.find('.');
        const std::string_view head = std::string_view(name).substr(0, dot);
        const lua::NativeProperty* property = lua::NativeProperty::find(L, target, head);
        if (property == nullptr) {
            return std::nullopt;
        }

        // One level of components reaches into a `Vec2`, a `Vec3` or a `Color`, such as `position.x` or `color.a`.
        NativeField field{.storage = lua_touserdata(L, target), .property = property};
        if (dot != std::string::npos) {
            const std::string_view tail = std::string_view(name).substr(dot + 1);
            const std::string_view components = componentsOf(property->kind);
            if (tail.size() != 1 || components.find(tail.front()) == std::string_view::npos) {
                return std::nullopt;
            }

            field.component = static_cast<int>(components.find(tail.front()));
        }

        const bool number = field.component >= 0 || property->kind == lua::NativeProperty::Kind::Number;
        if (names.size() == 2 && !number) {
            return std::nullopt;
        }

        fields.push_back(field);
    }

    return fields;
}

std::string_view TweenBinding::componentsOf(lua::NativeProperty::Kind kind) noexcept {
    switch (kind) {
    case lua::NativeProperty::Kind::Vector:
        return "xy";
    case lua::NativeProperty::Kind::Vector3:
        return "xyz";
    case lua::NativeProperty::Kind::Color:
        return "rgba";
    case lua::NativeProperty::Kind::Number:
    case lua::NativeProperty::Kind::Rotation:
        break;
    }

    return {};
}

haylen::core::Variant TweenBinding::readNativeField(const NativeField& field) {
    lua::NativeProperty::Values values{};
    static_cast<void>(field.property->read(field.storage, values));

    if (field.component >= 0) {
        return haylen::core::Variant::fromNumber(values[static_cast<std::size_t>(field.component)]);
    }

    switch (field.property->kind) {
    case lua::NativeProperty::Kind::Vector:
        return haylen::core::Variant::fromVec2({values[0], values[1]});
    case lua::NativeProperty::Kind::Color:
        return haylen::core::Variant::fromColor({values[0], values[1], values[2], values[3]});
    case lua::NativeProperty::Kind::Vector3:
        return haylen::core::Variant::fromVec3({values[0], values[1], values[2]});
    case lua::NativeProperty::Kind::Rotation:
        return haylen::core::Variant::fromQuat({values[0], values[1], values[2], values[3]});
    case lua::NativeProperty::Kind::Number:
        break;
    }

    return haylen::core::Variant::fromNumber(values[0]);
}

haylen::core::Variant TweenBinding::readNative(const std::vector<NativeField>& fields) {
    if (fields.size() != 2) {
        return readNativeField(fields.front());
    }

    const auto x = static_cast<float>(readNativeField(fields[0]).getNumber());
    const auto y = static_cast<float>(readNativeField(fields[1]).getNumber());
    return haylen::core::Variant::fromVec2({x, y});
}

bool TweenBinding::writeNativeNumber(const NativeField& field, float number) {
    lua::NativeProperty::Values values{};
    if (!field.property->read(field.storage, values)) {
        return false;
    }

    values[static_cast<std::size_t>(std::max(field.component, 0))] = number;
    return field.property->write(field.storage, values);
}

// Returns whether the value reached the object, which a released object no longer takes.
bool TweenBinding::writeNative(const std::vector<NativeField>& fields, const haylen::core::Variant& value) {
    if (fields.size() == 2) {
        const haylen::math::Vec2 vector = value.getVec2();
        const bool wroteX = writeNativeNumber(fields[0], vector.x);
        const bool wroteY = writeNativeNumber(fields[1], vector.y);
        return wroteX && wroteY;
    }

    const NativeField& field = fields.front();
    lua::NativeProperty::Values values{};
    switch (value.getKind()) {
    case haylen::core::Variant::Kind::Number:
        return writeNativeNumber(field, static_cast<float>(value.getNumber()));
    case haylen::core::Variant::Kind::Vec2:
        lua::NativeProperty::pack(value.getVec2(), values);
        return field.property->write(field.storage, values);
    case haylen::core::Variant::Kind::Color:
        lua::NativeProperty::pack(value.getColor(), values);
        return field.property->write(field.storage, values);
    case haylen::core::Variant::Kind::Vec3:
        lua::NativeProperty::pack(value.getVec3(), values);
        return field.property->write(field.storage, values);
    case haylen::core::Variant::Kind::Quat:
        lua::NativeProperty::pack(value.getQuat(), values);
        return field.property->write(field.storage, values);
    case haylen::core::Variant::Kind::String:
    case haylen::core::Variant::Kind::Null:
    case haylen::core::Variant::Kind::Bool:
    case haylen::core::Variant::Kind::Integer:
    case haylen::core::Variant::Kind::Vec4:
    case haylen::core::Variant::Kind::Dvec3:
    case haylen::core::Variant::Kind::Object:
    case haylen::core::Variant::Kind::List:
    case haylen::core::Variant::Kind::Map:
        break;
    }

    // No native property holds text, so a text value reaches nothing.
    return false;
}

haylen::core::Variant TweenBinding::readCurrent(Builder& builder, const std::vector<std::string>& names) {
    if (const std::optional<std::vector<NativeField>> fields = findNativeFields(builder.state, builder.target, names)) {
        if (lua::NativeProperty::Values values{}; !fields->front().property->read(fields->front().storage, values)) {
            throw std::runtime_error("Cannot tween an object that was already released.");
        }

        return readNative(*fields);
    }

    return ScriptedTrack::read(builder.state, builder.target, ScriptedTrack::split(names));
}

haylen::core::Variant TweenBinding::readLike(lua_State* L, int index, const haylen::core::Variant& current, std::string_view name) {
    const std::string field(name);
    switch (current.getKind()) {
    case haylen::core::Variant::Kind::Number:
        if (lua_type(L, index) != LUA_TNUMBER) {
            throw std::runtime_error(std::format("The tween value of \"{}\" must be a number.", field));
        }

        return haylen::core::Variant::fromNumber(lua_tonumber(L, index));
    case haylen::core::Variant::Kind::Vec2:
        if (lua_istable(L, index) && !lua::Stack::is<haylen::math::Vec2>(L, index)) {
            throw std::runtime_error(std::format("The tween value of \"{}\" has three numbers, but the field takes two. Give it two numbers, or name a \"Vec3\" field.", field));
        }

        return haylen::core::Variant::fromVec2(lua::Stack::read<haylen::math::Vec2>(L, index));
    case haylen::core::Variant::Kind::Color:
        return haylen::core::Variant::fromColor(lua::Stack::read<haylen::math::Color>(L, index));
    case haylen::core::Variant::Kind::Vec3:
        return haylen::core::Variant::fromVec3(lua::Stack::read<haylen::math::Vec3>(L, index));
    case haylen::core::Variant::Kind::Quat:
        return haylen::core::Variant::fromQuat(lua::Stack::read<haylen::math::Quat>(L, index));
    case haylen::core::Variant::Kind::String:
        if (lua_type(L, index) != LUA_TSTRING) {
            throw std::runtime_error(std::format("The tween value of \"{}\" must be a text.", field));
        }

        return haylen::core::Variant::fromString(lua::Stack::read<std::string>(L, index));
    case haylen::core::Variant::Kind::Null:
    case haylen::core::Variant::Kind::Bool:
    case haylen::core::Variant::Kind::Integer:
    case haylen::core::Variant::Kind::Vec4:
    case haylen::core::Variant::Kind::Dvec3:
    case haylen::core::Variant::Kind::Object:
    case haylen::core::Variant::Kind::List:
    case haylen::core::Variant::Kind::Map:
        break;
    }

    return current;
}

void TweenBinding::addProperty(Builder& builder, const std::vector<std::string>& names, haylen::core::TweenProperty property) {
    lua_State* L = builder.state;
    if (std::optional<std::vector<NativeField>> fields = findNativeFields(L, builder.target, names)) {
        // A native property is animated without running Lua, and the lifetime of the object as an owner ends when the collector takes it, so the track never writes into storage that is gone.
        // clang-format off
        builder.tween->addTrack(std::make_unique<haylen::core::PropertyTrack>(lua::Owners::getLifetime(L, builder.target), names,
            [fields = *fields] { return readNative(fields); },
            [fields = *fields](const haylen::core::Variant& value) { return writeNative(fields, value); },
            std::move(property)));
        // clang-format on

        return;
    }

    if (!builder.scripted) {
        builder.scripted = std::make_unique<ScriptedTrack>(L, builder.target);
    }

    builder.scripted->add(names, std::move(property));
}

void TweenBinding::finishTracks(Builder& builder) {
    if (builder.scripted) {
        builder.tween->addTrack(std::move(builder.scripted));
    }
}

void TweenBinding::checkTarget(lua_State* L, int index) {
    const int type = lua_type(L, index);
    if (type != LUA_TTABLE && type != LUA_TUSERDATA) {
        throw std::runtime_error(std::format("A tween target must be a table or a userdata, not {}.", luaL_typename(L, index)));
    }
}

// Makes the property of the field from the given value on top of the stack, which it pops, and for `fromTo` from the end value of the field in the table at `ends`.
haylen::core::TweenProperty TweenBinding::makeProperty(lua_State* L, haylen::core::TweenProperty::Mode mode, const std::string& name, const haylen::core::Variant& current, int ends) {
    const haylen::core::Variant given = readLike(L, -1, current, name);
    lua_pop(L, 1);

    switch (mode) {
    case haylen::core::TweenProperty::Mode::To:
        break;
    case haylen::core::TweenProperty::Mode::From:
        return haylen::core::TweenProperty::from(given);
    case haylen::core::TweenProperty::Mode::By:
        return haylen::core::TweenProperty::by(given);
    case haylen::core::TweenProperty::Mode::FromTo: {
        if (lua_getfield(L, ends, name.c_str()) == LUA_TNIL) {
            throw std::runtime_error(std::format("A \"tween.fromTo\" call needs an end value for the field \"{}\".", name));
        }

        const haylen::core::Variant end = readLike(L, -1, current, name);
        lua_pop(L, 1);
        return haylen::core::TweenProperty::fromTo(given, end);
    }
    }

    return haylen::core::TweenProperty::to(given);
}

// Shared by `to`, `from`, `by` and `fromTo`: `tween.to(target, seconds, values, options)` and `tween.fromTo(target, seconds, from, to, options)`.
int TweenBinding::startValues(lua_State* L, haylen::core::TweenProperty::Mode mode) {
    checkTarget(L, 1);
    const bool pair = mode == haylen::core::TweenProperty::Mode::FromTo;
    const int values = 3;
    const int ends = pair ? 4 : 0;
    const int optionsArgument = pair ? 5 : 4;
    const auto seconds = lua::Stack::read<float>(L, 2);
    luaL_checktype(L, values, LUA_TTABLE);
    if (pair) {
        luaL_checktype(L, ends, LUA_TTABLE);
    }

    int options = 0;
    std::optional<lua::Options> fields;
    if (!lua_isnoneornil(L, optionsArgument)) {
        luaL_checktype(L, optionsArgument, LUA_TTABLE);
        fields = lua::Options(L, optionsArgument, {kCommonFields, kTweenFields, kShapeFields});
        options = optionsArgument;
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const std::shared_ptr<haylen::core::PropertyTween> tween = createTween(L, seconds, fields, options, owner);

    Builder builder{.state = L, .target = 1, .options = options, .fields = fields, .tween = tween.get()};
    lua_pushnil(L);
    while (lua_next(L, values) != 0) {
        luaL_argcheck(L, lua_type(L, -2) == LUA_TSTRING, values, "tween fields are named by strings");
        const std::string name = lua_tostring(L, -2);
        const std::vector<std::string> names{name};
        const haylen::core::Variant current = readCurrent(builder, names);
        haylen::core::TweenProperty property = makeProperty(L, mode, name, current, ends);
        property.setInterpolation(getInterpolation(L, fields, options, name, current.getKind()));
        applyShape(L, fields, property);
        addProperty(builder, names, std::move(property));
    }

    finishTracks(builder);

    // A `from` tween shows its start values right away, even while its delay runs.
    if (mode == haylen::core::TweenProperty::Mode::From) {
        tween->renderStart();
    }

    start(L, tween, tween, fields, owner);
    return 1;
}

int TweenBinding::to(lua_State* L) {
    return startValues(L, haylen::core::TweenProperty::Mode::To);
}

int TweenBinding::from(lua_State* L) {
    return startValues(L, haylen::core::TweenProperty::Mode::From);
}

int TweenBinding::by(lua_State* L) {
    return startValues(L, haylen::core::TweenProperty::Mode::By);
}

int TweenBinding::fromTo(lua_State* L) {
    return startValues(L, haylen::core::TweenProperty::Mode::FromTo);
}

std::vector<std::string> TweenBinding::readFieldNames(lua_State* L, int options, std::vector<std::string> defaults) {
    if (options == 0) {
        return defaults;
    }

    if (lua_getfield(L, options, "field") == LUA_TNIL) {
        lua_pop(L, 1);
        return defaults;
    }

    std::vector<std::string> names;
    if (lua_type(L, -1) == LUA_TSTRING) {
        names.emplace_back(lua_tostring(L, -1));
    } else if (lua_istable(L, -1) && lua_rawlen(L, -1) == 2) {
        for (lua_Integer index = 1; index <= 2; ++index) {
            lua_rawgeti(L, -1, index);
            names.push_back(lua::Stack::read<std::string>(L, -1));
            lua_pop(L, 1);
        }
    } else {
        throw std::runtime_error("The tween option \"field\" must be a field name or a list of two number field names.");
    }

    lua_pop(L, 1);
    return names;
}

// Shared by the ready-made tweens, which take the target, the seconds, one value of their own and the options. The `make` function turns that value into the property of the fields the tween animates.
int TweenBinding::startReadyMade(lua_State* L, std::initializer_list<lua::Table::FieldNames> extra, Defaults defaults, const std::function<haylen::core::TweenProperty(Builder&, const haylen::core::Variant&)>& make) {
    checkTarget(L, 1);
    const auto seconds = lua::Stack::read<float>(L, 2);
    luaL_checkany(L, 3);
    int options = 0;
    std::optional<lua::Options> fields;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        std::vector<lua::Table::FieldNames> allowed{kCommonFields, kTweenFields, kFieldFields};
        allowed.insert(allowed.end(), extra.begin(), extra.end());
        fields = lua::Options(L, 4, std::span<const lua::Table::FieldNames>(allowed));
        options = 4;
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const std::shared_ptr<haylen::core::PropertyTween> tween = createTween(L, seconds, fields, options, owner);

    Builder builder{.state = L, .target = 1, .options = options, .fields = fields, .tween = tween.get()};
    std::vector<std::string> fallback = defaults.solid != nullptr && isSolid(L, 1, defaults.solid) ? std::vector<std::string>{defaults.solid} : std::move(defaults.flat);
    const std::vector<std::string> names = readFieldNames(L, options, std::move(fallback));
    const haylen::core::Variant current = readCurrent(builder, names);
    haylen::core::TweenProperty property = make(builder, current);
    if (property.getInterpolation() == haylen::core::VariantMath::Interpolation::Linear) {
        property.setInterpolation(getInterpolation(L, fields, options, names.front(), current.getKind()));
    }

    addProperty(builder, names, std::move(property));
    finishTracks(builder);

    // Values that follow the main one, such as the heading of a path, begin after it.
    for (auto& [pendingNames, pendingProperty] : builder.pending) {
        addProperty(builder, pendingNames, std::move(pendingProperty));
    }

    finishTracks(builder);

    start(L, tween, tween, fields, owner);
    return 1;
}

TweenBinding::Defaults TweenBinding::getPlaceFields() {
    return {.flat = {"x", "y"}, .solid = "position"};
}

std::vector<haylen::math::Vec3> TweenBinding::readPoints(lua_State* L, int index, const haylen::core::Variant& current) {
    luaL_checktype(L, index, LUA_TTABLE);
    if (current.getKind() == haylen::core::Variant::Kind::Vec3) {
        return lua::Stack::read<std::vector<haylen::math::Vec3>>(L, index);
    }

    std::vector<haylen::math::Vec3> points;
    for (const haylen::math::Vec2 point : lua::Stack::read<std::vector<haylen::math::Vec2>>(L, index)) {
        points.push_back({point.x, point.y, 0.0F});
    }

    return points;
}

haylen::core::Variant TweenBinding::pointLike(const haylen::core::Variant& current, haylen::math::Vec3 point) {
    return current.getKind() == haylen::core::Variant::Kind::Vec3 ? haylen::core::Variant::fromVec3(point) : haylen::core::Variant::fromVec2({point.x, point.y});
}

bool TweenBinding::isSolid(lua_State* L, int target, const char* field) {
    if (const lua::NativeProperty* property = lua::NativeProperty::find(L, target, field)) {
        return property->kind == lua::NativeProperty::Kind::Vector3;
    }

    if (!lua_istable(L, target)) {
        return false;
    }

    lua_getfield(L, target, field);
    const bool solid = lua::Userdata::test<haylen::math::Vec3>(L, -1) != nullptr;
    lua_pop(L, 1);
    return solid;
}

// Reads the value at index 3, whose one number stands for every axis of a vector.
haylen::core::Variant TweenBinding::readUniform(lua_State* L, const haylen::core::Variant& current, std::string_view name) {
    if (lua_type(L, 3) == LUA_TNUMBER && current.getKind() != haylen::core::Variant::Kind::Number) {
        const auto uniform = lua::Stack::read<float>(L, 3);
        return current.getKind() == haylen::core::Variant::Kind::Vec3 ? haylen::core::Variant::fromVec3({uniform, uniform, uniform}) : haylen::core::Variant::fromVec2({uniform, uniform});
    }

    return readLike(L, 3, current, name);
}

void TweenBinding::requireVector(const haylen::core::Variant& current, const char* kind) {
    if (current.getKind() != haylen::core::Variant::Kind::Vec2 && current.getKind() != haylen::core::Variant::Kind::Vec3) {
        throw std::runtime_error(std::format("A {} tween needs a \"Vec2\" field, a \"Vec3\" field or a pair of number fields.", kind));
    }
}

void TweenBinding::requireNumberOrVector(const haylen::core::Variant& current, const char* kind) {
    if (current.getKind() != haylen::core::Variant::Kind::Number && current.getKind() != haylen::core::Variant::Kind::Vec2 && current.getKind() != haylen::core::Variant::Kind::Vec3) {
        throw std::runtime_error(std::format("A {} tween needs a number field, a \"Vec2\" field, a \"Vec3\" field or a pair of number fields.", kind));
    }
}

int TweenBinding::move(lua_State* L) {
    return startReadyMade(L, {}, getPlaceFields(), [](Builder& builder, const haylen::core::Variant& current) { return haylen::core::TweenProperty::to(readLike(builder.state, 3, current, "position")); });
}

int TweenBinding::scale(lua_State* L) {
    return startReadyMade(L, {}, {.flat = {"scaleX", "scaleY"}, .solid = "scale"}, [](Builder& builder, const haylen::core::Variant& current) { return haylen::core::TweenProperty::to(readUniform(builder.state, current, "scale")); });
}

int TweenBinding::rotate(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {}, {.flat = {"rotation"}}, [](Builder& builder, const haylen::core::Variant& current) {
        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(readLike(builder.state, 3, current, "rotation"));
        property.setInterpolation(haylen::core::VariantMath::Interpolation::Angle);
        return property;
    });
    // clang-format on
}

int TweenBinding::fade(lua_State* L) {
    return startReadyMade(L, {}, {.flat = {"color.a"}}, [](Builder& builder, const haylen::core::Variant& current) { return haylen::core::TweenProperty::to(readLike(builder.state, 3, current, "alpha")); });
}

int TweenBinding::tint(lua_State* L) {
    return startReadyMade(L, {}, {.flat = {"color"}}, [](Builder& builder, const haylen::core::Variant& current) { return haylen::core::TweenProperty::to(readLike(builder.state, 3, current, "color")); });
}

int TweenBinding::jump(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {kJumpFields}, getPlaceFields(), [](Builder& builder, const haylen::core::Variant& current) {
        const bool solid = current.getKind() == haylen::core::Variant::Kind::Vec3;
        float power = solid ? 1.0F : 100.0F;
        int jumps = 1;
        if (builder.fields) {
            builder.fields->read("power", power);
            builder.fields->read("jumps", jumps);
        }

        requireVector(current, "jump");
        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(readLike(builder.state, 3, current, "position"));
        property.setMotion(haylen::core::TweenMotion::jump(power, jumps));
        return property;
    });
    // clang-format on
}

// The path starts where the target is and ends at the last point. With `orient`, the `rotation` field turns along the path.
int TweenBinding::path(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {kPathFields}, getPlaceFields(), [](Builder& builder, const haylen::core::Variant& current) {
        lua_State* state = builder.state;
        requireVector(current, "path");
        bool curved = true;
        bool closed = false;
        bool orient = false;
        std::string orientField = "rotation";
        if (builder.fields) {
            builder.fields->read("curved", curved);
            builder.fields->read("closed", closed);
            builder.fields->read("orient", orient);
            builder.fields->read("orientField", orientField);
        }

        const bool solid = current.getKind() == haylen::core::Variant::Kind::Vec3;
        std::vector<haylen::math::Vec3> points = readPoints(state, 3, current);
        const haylen::core::Variant end = closed || points.empty() ? current : pointLike(current, points.back());
        const std::shared_ptr<haylen::core::TweenMotion> motion = haylen::core::TweenMotion::path(std::move(points), curved, closed);
        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(end);
        property.setMotion(motion);

        if (orient) {
            const std::vector<std::string> names{orientField};
            const haylen::core::Variant rotation = readCurrent(builder, names);
            if (rotation.getKind() != (solid ? haylen::core::Variant::Kind::Quat : haylen::core::Variant::Kind::Number)) {
                throw std::runtime_error(std::format("The field \"{}\" that \"orient\" turns must be {}.", orientField, solid ? "a \"Quat\"" : "a number"));
            }

            haylen::core::TweenProperty heading = haylen::core::TweenProperty::to(rotation);
            heading.setMotion(haylen::core::TweenMotion::orientation(motion));
            builder.pending.emplace_back(names, std::move(heading));
        }

        return property;
    });
    // clang-format on
}

int TweenBinding::bezier(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {}, getPlaceFields(), [](Builder& builder, const haylen::core::Variant& current) {
        requireVector(current, "Bézier");
        std::vector<haylen::math::Vec3> points = readPoints(builder.state, 3, current);
        if (points.size() < 2 || points.size() > 3) {
            throw std::runtime_error("A Bézier tween needs one or two control points followed by the end point.");
        }

        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(pointLike(current, points.back()));
        points.pop_back();
        property.setMotion(haylen::core::TweenMotion::bezier(std::move(points)));
        return property;
    });
    // clang-format on
}

// Blinks `count` times between the current value and a hidden one, 0 for alpha by default, and ends on the current value.
int TweenBinding::blink(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {kBlinkFields}, {.flat = {"color.a"}}, [](Builder& builder, const haylen::core::Variant& current) {
        lua_State* state = builder.state;
        const auto count = lua::Stack::read<int>(state, 3);
        haylen::core::Variant hidden = current.getKind() == haylen::core::Variant::Kind::Color ? haylen::core::Variant::fromColor(haylen::math::Color::transparent()) : haylen::core::Variant::fromNumber(0.0);
        if (builder.options != 0 && lua_getfield(state, builder.options, "hidden") != LUA_TNIL) {
            hidden = readLike(state, -1, current, "hidden");
        } else if (current.getKind() != haylen::core::Variant::Kind::Number && current.getKind() != haylen::core::Variant::Kind::Color) {
            throw std::runtime_error("A blink of a \"Vec2\" or a text needs the \"hidden\" option.");
        }

        if (builder.options != 0) {
            lua_pop(state, 1);
        }

        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(hidden);
        property.setMotion(haylen::core::TweenMotion::blink(count));
        return property;
    });
    // clang-format on
}

// A strength of one number shakes both axes of a `Vec2` by the same amount.
int TweenBinding::shake(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {kShakeFields}, getPlaceFields(), [](Builder& builder, const haylen::core::Variant& current) {
        lua_State* state = builder.state;
        int vibrato = 10;
        float randomness = haylen::math::Math::kHalfPi;
        auto seed = static_cast<std::uint32_t>(std::random_device{}());
        if (builder.fields) {
            builder.fields->read("vibrato", vibrato);
            builder.fields->read("randomness", randomness);
            builder.fields->read("seed", seed);
        }

        requireNumberOrVector(current, "shake");
        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(readUniform(state, current, "strength"));
        property.setMotion(haylen::core::TweenMotion::shake(vibrato, randomness, seed));
        return property;
    });
    // clang-format on
}

int TweenBinding::punch(lua_State* L) {
    // clang-format off
    return startReadyMade(L, {kPunchFields}, getPlaceFields(), [](Builder& builder, const haylen::core::Variant& current) {
        lua_State* state = builder.state;
        int vibrato = 10;
        float elasticity = 1.0F;
        if (builder.fields) {
            builder.fields->read("vibrato", vibrato);
            builder.fields->read("elasticity", elasticity);
        }

        requireNumberOrVector(current, "punch");
        haylen::core::TweenProperty property = haylen::core::TweenProperty::to(readLike(state, 3, current, "offset"));
        property.setMotion(haylen::core::TweenMotion::punch(vibrato, elasticity));
        return property;
    });
    // clang-format on
}

int TweenBinding::timeline(lua_State* L) {
    int options = 0;
    std::optional<lua::Options> fields;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        fields = lua::Options(L, 1, {kCommonFields, kTimelineFields});
        options = 1;
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const auto created = std::make_shared<haylen::core::Timeline>();
    configure(L, fields, options, owner, *created);
    start(L, created, nullptr, fields, owner);
    rememberOwner(L, lua_gettop(L), owner);
    return 1;
}

// Builds one tween per target with `make(target, index)` and places them in a new timeline, each one starting `each` seconds after the previous one.
int TweenBinding::stagger(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const auto each = lua::Stack::read<float>(L, 2);
    luaL_checktype(L, 3, LUA_TFUNCTION);
    int options = 0;
    std::optional<lua::Options> fields;
    haylen::core::Timeline::StaggerOrigin origin = haylen::core::Timeline::StaggerOrigin::Start;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        fields = lua::Options(L, 4, {kCommonFields, kTimelineFields, kStaggerFields});
        fields->read("origin", origin);
        options = 4;
    }

    std::vector<std::shared_ptr<haylen::core::Tween>> tweens;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 1));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_pushvalue(L, 3);
        lua_rawgeti(L, 1, index);
        lua_pushinteger(L, index);
        lua_call(L, 2, 1);
        try {
            tweens.push_back(check(L, -1));
        } catch (const lua::ValueError& error) {
            throw std::invalid_argument(std::format("The function of a stagger returns a tween or a timeline for each item, and the result of the item {} is invalid: {}.", index, error.getReason()));
        }

        lua_pop(L, 1);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const auto created = std::make_shared<haylen::core::Timeline>();
    created->stagger(std::move(tweens), each, origin);
    configure(L, fields, options, owner, *created);
    start(L, created, nullptr, fields, owner);
    rememberOwner(L, lua_gettop(L), owner);
    return 1;
}

int TweenBinding::cancelTag(lua_State* L) {
    getClient(L).cancelTag(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int TweenBinding::completeTag(lua_State* L) {
    getClient(L).completeTag(lua::Stack::read<std::string_view>(L, 1), {.withCallbacks = lua_isnoneornil(L, 2) || lua_toboolean(L, 2) != 0, .next = nullptr});
    return 0;
}

int TweenBinding::pauseTag(lua_State* L) {
    getClient(L).pauseTag(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int TweenBinding::resumeTag(lua_State* L) {
    getClient(L).resumeTag(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int TweenBinding::setTimeScale(lua_State* L) {
    getClient(L).setTimeScale(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<float>(L, 2));
    return 0;
}

int TweenBinding::getTimeScale(lua_State* L) {
    lua::Stack::push(L, getClient(L).getTimeScale(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// Only a table or a userdata can be the target of a tween, so any other value has no tween to cancel.
int TweenBinding::cancelTarget(lua_State* L) {
    luaL_checkany(L, 1);
    const int type = lua_type(L, 1);
    if (type == LUA_TTABLE || type == LUA_TUSERDATA) {
        lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getModule<lua::modules::TweenModule>().cancelTarget(lua::Owners::getLifetime(L, 1));
    }

    return 0;
}

int TweenBinding::cancelAll(lua_State* L) {
    getClient(L).cancelAll();
    return 0;
}

int TweenBinding::size(lua_State* L) {
    lua::Stack::push(L, getClient(L).getCount());
    return 1;
}

// A curve that a function gives is held through the owner of the curve, so the end of the owner removes the curve and lets go of the function.
int TweenBinding::addEasing(lua_State* L) {
    const std::string name(lua::Stack::read<std::string_view>(L, 1));
    luaL_checkany(L, 2);
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kEasingFields});
    const int owner = lua::Owners::pushOwner(L, fields);
    haylen::math::EasingCurve curve = lua_isfunction(L, 2) ? lua::Converter<haylen::math::EasingCurve>::readFunction(L, 2, owner) : lua::Stack::read<haylen::math::EasingCurve>(L, 2);
    const haylen::core::Lifetime lifetime = owner == 0 ? haylen::core::Lifetime() : lua::Owners::getLifetime(L, owner);
    lua::Runtime::getEngine(L).getService<haylen::core::EasingRegistry>().add(name, std::move(curve), lifetime);
    return 0;
}

int TweenBinding::removeEasing(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::core::EasingRegistry>().remove(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

// `tween.addInterpolator(name, interpolate, options)`: the function `interpolate(from, to, progress)` blends a value, and the end of the owner removes the interpolator and lets go of the function.
int TweenBinding::addInterpolator(lua_State* L) {
    const std::string name(lua::Stack::read<std::string_view>(L, 1));
    luaL_checktype(L, 2, LUA_TFUNCTION);
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kEasingFields});
    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner == 0 ? haylen::core::Lifetime() : lua::Owners::getLifetime(L, owner);
    const auto functions = std::make_shared<const ScriptedMotion::Functions>(ScriptedMotion::Functions{.label = "interpolator \"" + name + "\"", .evaluate = std::make_shared<const lua::Owners::Function>(L, 2, owner), .distance = nullptr});
    const auto shape = std::make_shared<const ScriptedMotion>(lua::Runtime::getMainThread(L), functions, haylen::core::Variant());
    // clang-format off
    haylen::core::TweenProperty::Interpolator interpolate = [shape](const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) {
        return shape->evaluate(from, to, progress);
    };
    // clang-format on
    lua::Runtime::getEngine(L).getService<haylen::core::InterpolatorRegistry>().add(name, std::move(interpolate), lifetime);
    return 0;
}

int TweenBinding::removeInterpolator(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::core::InterpolatorRegistry>().remove(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

// `tween.addMotion(name, {evaluate, distance}, options)`: `evaluate(from, to, progress, parameters)` places a value along the motion and `distance(from, to, parameters)`, when it is given, measures how far it travels for tweens that move by speed. Every tween that follows the motion keeps the parameters of its own options.
int TweenBinding::addMotion(lua_State* L) {
    const std::string name(lua::Stack::read<std::string_view>(L, 1));
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options given(L, 2, {kMotionFunctions});
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kEasingFields});
    const int owner = lua::Owners::pushOwner(L, fields);
    if (!given.push("evaluate") || !lua_isfunction(L, -1)) {
        throw std::runtime_error(std::format("The motion \"{}\" needs the function \"evaluate\".", name));
    }

    const auto evaluate = std::make_shared<const lua::Owners::Function>(L, lua_gettop(L), owner);
    lua_pop(L, 1);
    std::shared_ptr<const lua::Owners::Function> distance;
    if (given.push("distance")) {
        if (!lua_isfunction(L, -1)) {
            throw std::runtime_error(std::format("The field \"distance\" of the motion \"{}\" must be a function.", name));
        }

        distance = std::make_shared<const lua::Owners::Function>(L, lua_gettop(L), owner);
        lua_pop(L, 1);
    }

    const auto functions = std::make_shared<const ScriptedMotion::Functions>(ScriptedMotion::Functions{.label = "motion \"" + name + "\"", .evaluate = evaluate, .distance = distance});
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    haylen::core::MotionRegistry::Factory factory = [main, functions](const haylen::core::Variant& parameters) {
        return std::make_shared<ScriptedMotion>(main, functions, parameters);
    };
    // clang-format on
    const haylen::core::Lifetime lifetime = owner == 0 ? haylen::core::Lifetime() : lua::Owners::getLifetime(L, owner);
    lua::Runtime::getEngine(L).getService<haylen::core::MotionRegistry>().add(name, std::move(factory), lifetime);
    return 0;
}

int TweenBinding::removeMotion(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::core::MotionRegistry>().remove(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

// Shared by `to`, `from`, `by` and `fromTo` of a scheduler: `scheduler:to(target, seconds, values, options)` and `scheduler:fromTo(target, seconds, from, to, options)`. The fields animate in the order of their names, so every player begins them alike, and a tween without an owner belongs to the scheduler, so it ends once nothing holds the scheduler.
int TweenBinding::startStep(lua_State* L, haylen::core::TweenProperty::Mode mode) {
    haylen::core::TweenScheduler& scheduler = lua::Userdata::check<haylen::core::TweenScheduler>(L, 1);
    const int target = 2;
    checkTarget(L, target);
    const bool pair = mode == haylen::core::TweenProperty::Mode::FromTo;
    const int values = 4;
    const int ends = pair ? 5 : 0;
    const auto seconds = lua::Stack::read<float>(L, 3);
    luaL_checktype(L, values, LUA_TTABLE);
    if (pair) {
        luaL_checktype(L, ends, LUA_TTABLE);
    }

    const int optionsArgument = pair ? 6 : 5;
    const std::optional<lua::Options> fields = lua::Options::find(L, optionsArgument, {kStepFields, kShapeFields});
    const int options = fields ? optionsArgument : 0;
    int owner = lua::Owners::pushOwner(L, fields);
    if (owner == 0) {
        lua_pushvalue(L, 1);
        owner = lua_gettop(L);
    }

    haylen::core::TweenScheduler::Options stepOptions;
    stepOptions.owner = lua::Owners::getLifetime(L, owner);
    if (fields) {
        fields->read("delay", stepOptions.delay);
        fields->read("repeatCount", stepOptions.repeatCount);
        fields->read("loopMode", stepOptions.loopMode);
        stepOptions.ease = readEase(L, options, owner);
        haylen::core::Tween::Callbacks callbacks;
        readCallbacks(L, options, owner, callbacks);
        stepOptions.complete = std::move(callbacks.complete);
    }

    std::vector<std::string> names;
    lua_pushnil(L);
    while (lua_next(L, values) != 0) {
        luaL_argcheck(L, lua_type(L, -2) == LUA_TSTRING, values, "tween fields are named by strings");
        names.emplace_back(lua_tostring(L, -2));
        lua_pop(L, 1);
    }

    std::ranges::sort(names);
    Builder builder{.state = L, .target = target, .options = options, .fields = fields};
    std::vector<haylen::core::TweenScheduler::Value> stepValues;
    for (const std::string& name : names) {
        const std::vector<std::string> path{name};
        const haylen::core::Variant current = readCurrent(builder, path);
        lua_getfield(L, values, name.c_str());
        haylen::core::TweenProperty property = makeProperty(L, mode, name, current, ends);
        property.setInterpolation(getInterpolation(L, fields, options, name, current.getKind()));
        applyShape(L, fields, property);
        stepValues.push_back({.access = accessFields(L, target, path), .property = std::move(property)});
    }

    haylen::core::Connection connection = scheduler.add(lua::Owners::getLifetime(L, target), std::move(stepValues), seconds, std::move(stepOptions));
    lua::Owners::add(L, owner, connection);
    lua::Userdata::emplace<StepTween>(L, StepTween{.connection = std::move(connection)});
    lua::Owners::hold(L, owner);
    return 1;
}

haylen::core::PropertyTrack::Access TweenBinding::accessFields(lua_State* L, int target, const std::vector<std::string>& names) {
    if (std::optional<std::vector<NativeField>> found = findNativeFields(L, target, names)) {
        // clang-format off
        return {
            .read = [fields = *found] { return readNative(fields); },
            .write = [fields = *found](const haylen::core::Variant& value) { return writeNative(fields, value); },
        };
        // clang-format on
    }

    auto reference = std::make_shared<lua::WeakReference>(L, target);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    return {
        .read = [reference, paths = ScriptedTrack::split(names), main] { return readFields(main, *reference, paths); },
        .write = [reference, paths = ScriptedTrack::split(names), main](const haylen::core::Variant& value) { return writeFields(main, *reference, paths, value); },
    };
    // clang-format on
}

haylen::core::Variant TweenBinding::readFields(lua_State* main, const lua::WeakReference& target, const std::vector<std::vector<std::string>>& paths) {
    haylen::core::Variant current;
    // clang-format off
    lua::Runtime::protectedRun(main, [&target, &paths, &current](lua_State* L) {
        if (target.push(L)) {
            current = ScriptedTrack::read(L, -1, paths);
            lua_pop(L, 1);
        }
    });
    // clang-format on
    return current;
}

// Returns whether the target still lives, so a tween of a target that the collector took ends.
bool TweenBinding::writeFields(lua_State* main, const lua::WeakReference& target, const std::vector<std::vector<std::string>>& paths, const haylen::core::Variant& value) {
    bool reached = false;
    // clang-format off
    lua::Runtime::protectedRun(main, [&target, &paths, &value, &reached](lua_State* L) {
        if (!target.push(L)) {
            return;
        }

        reached = true;
        ScriptedTrack::write(L, lua_gettop(L), paths, value);
        lua_pop(L, 1);
    });
    // clang-format on
    return reached;
}

// Makes the scheduler of a simulation with `tween.newScheduler()`, whose tweens run only when `scheduler:advance(seconds)` counts a step.
int TweenBinding::newScheduler(lua_State* L) {
    lua::Userdata::emplace<haylen::core::TweenScheduler>(L);
    return 1;
}

int TweenBinding::schedulerTo(lua_State* L) {
    return startStep(L, haylen::core::TweenProperty::Mode::To);
}

int TweenBinding::schedulerFrom(lua_State* L) {
    return startStep(L, haylen::core::TweenProperty::Mode::From);
}

int TweenBinding::schedulerBy(lua_State* L) {
    return startStep(L, haylen::core::TweenProperty::Mode::By);
}

int TweenBinding::schedulerFromTo(lua_State* L) {
    return startStep(L, haylen::core::TweenProperty::Mode::FromTo);
}

int TweenBinding::schedulerAdvance(lua_State* L) {
    lua::Userdata::check<haylen::core::TweenScheduler>(L, 1).advance(lua::Stack::read<float>(L, 2));
    return 0;
}

int TweenBinding::schedulerSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::core::TweenScheduler>(L, 1).size());
    return 1;
}

int TweenBinding::stepCancel(lua_State* L) {
    lua::Userdata::check<StepTween>(L, 1).connection.disconnect();
    return 0;
}

int TweenBinding::stepPaused(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<StepTween>(L, 1).connection.isBlocked());
    return 1;
}

int TweenBinding::stepSetPaused(lua_State* L) {
    lua::Userdata::check<StepTween>(L, 1).connection.setBlocked(lua::Stack::read<bool>(L, 3));
    return 0;
}

int TweenBinding::stepActive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<StepTween>(L, 1).connection.isConnected());
    return 1;
}

int TweenBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"to", &lua::Binding::native<&to>}, {"from", &lua::Binding::native<&from>}, {"by", &lua::Binding::native<&by>}, {"fromTo", &lua::Binding::native<&fromTo>}, {"move", &lua::Binding::native<&move>}, {"scale", &lua::Binding::native<&scale>}, {"rotate", &lua::Binding::native<&rotate>}, {"fade", &lua::Binding::native<&fade>}, {"tint", &lua::Binding::native<&tint>}, {"jump", &lua::Binding::native<&jump>}, {"path", &lua::Binding::native<&path>}, {"bezier", &lua::Binding::native<&bezier>}, {"blink", &lua::Binding::native<&blink>}, {"shake", &lua::Binding::native<&shake>}, {"punch", &lua::Binding::native<&punch>}, {"timeline", &lua::Binding::native<&timeline>}, {"stagger", &lua::Binding::native<&stagger>}, {"cancelTag", &lua::Binding::native<&cancelTag>}, {"completeTag", &lua::Binding::native<&completeTag>}, {"pauseTag", &lua::Binding::native<&pauseTag>}, {"resumeTag", &lua::Binding::native<&resumeTag>}, {"setTimeScale", &lua::Binding::native<&setTimeScale>}, {"timeScale", &lua::Binding::native<&getTimeScale>}, {"cancelTarget", &lua::Binding::native<&cancelTarget>}, {"cancelAll", &lua::Binding::native<&cancelAll>}, {"size", &lua::Binding::native<&size>}, {"addEasing", &lua::Binding::native<&addEasing>}, {"removeEasing", &lua::Binding::native<&removeEasing>}, {"addInterpolator", &lua::Binding::native<&addInterpolator>}, {"removeInterpolator", &lua::Binding::native<&removeInterpolator>}, {"addMotion", &lua::Binding::native<&addMotion>}, {"removeMotion", &lua::Binding::native<&removeMotion>}, {"newScheduler", &lua::Binding::native<&newScheduler>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

int TweenBinding::handlePlay(lua_State* L) {
    check(L, 1)->play();
    lua_settop(L, 1);
    return 1;
}

int TweenBinding::handlePause(lua_State* L) {
    check(L, 1)->pause();
    lua_settop(L, 1);
    return 1;
}

int TweenBinding::handleResume(lua_State* L) {
    check(L, 1)->resume();
    lua_settop(L, 1);
    return 1;
}

int TweenBinding::handleRestart(lua_State* L) {
    check(L, 1)->restart();
    lua_settop(L, 1);
    return 1;
}

int TweenBinding::handleReverse(lua_State* L) {
    check(L, 1)->reverse();
    lua_settop(L, 1);
    return 1;
}

// Seeks to seconds, or to a label of a timeline.
int TweenBinding::handleSeek(lua_State* L) {
    const std::shared_ptr<haylen::core::Tween> tween = check(L, 1);
    if (lua_type(L, 2) == LUA_TSTRING) {
        checkTimeline(L, 1).seekLabel(lua::Stack::read<std::string_view>(L, 2));
    } else {
        tween->seek(lua::Stack::read<double>(L, 2));
    }

    lua_settop(L, 1);
    return 1;
}

int TweenBinding::handleComplete(lua_State* L) {
    check(L, 1)->complete(lua_isnoneornil(L, 2) || lua_toboolean(L, 2) != 0);
    lua_settop(L, 1);
    return 1;
}

int TweenBinding::handleCancel(lua_State* L) {
    check(L, 1)->cancel();
    lua_settop(L, 1);
    return 1;
}

// Waits with `handle:waitAsync({owner, cancel})` for the next completion of the tween, and rejects with the code `cancelled` when the tween stops first.
int TweenBinding::handleWaitAsync(lua_State* L) {
    const std::shared_ptr<haylen::core::Tween> tween = check(L, 1);
    lua::Promise::checkOptions(L, 2);

    const lua::Promise promise(lua::Runtime::getEngine(L));
    promise.tie(L, 2, "tween:waitAsync");
    // clang-format off
    const auto settle = [promise](bool completed) {
        if (!completed) {
            promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The tween stopped before it completed."});
            return;
        }

        promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
    };
    // clang-format on

    if (!tween->isAlive()) {
        settle(tween->isCompleted());
    } else {
        static_cast<void>(tween->finished.connect(settle, {.once = true}));
    }

    promise.push(L);
    return 1;
}

int TweenBinding::handleAlive(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->isAlive());
    return 1;
}

int TweenBinding::handlePlaying(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->isPlaying());
    return 1;
}

int TweenBinding::handlePaused(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->isPaused());
    return 1;
}

int TweenBinding::handleReversed(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->isReversed());
    return 1;
}

int TweenBinding::handleCompleted(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->isCompleted());
    return 1;
}

int TweenBinding::handleProgress(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getProgress());
    return 1;
}

int TweenBinding::handleSetProgress(lua_State* L) {
    check(L, 1)->setProgress(lua::Stack::read<float>(L, 3));
    return 0;
}

int TweenBinding::handleTime(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getTime());
    return 1;
}

int TweenBinding::handleSetTime(lua_State* L) {
    check(L, 1)->seek(lua::Stack::read<double>(L, 3));
    return 0;
}

int TweenBinding::handleTimeScale(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getTimeScale());
    return 1;
}

int TweenBinding::handleSetTimeScale(lua_State* L) {
    check(L, 1)->setTimeScale(lua::Stack::read<float>(L, 3));
    return 0;
}

int TweenBinding::handleDuration(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getDuration());
    return 1;
}

int TweenBinding::handleTotalDuration(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getTotalDuration());
    return 1;
}

int TweenBinding::handleDelay(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getDelay());
    return 1;
}

int TweenBinding::handleTag(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getTag());
    return 1;
}

void TweenBinding::rememberOwner(lua_State* L, int timeline, int owner) {
    if (owner == 0) {
        return;
    }

    lua::Owners::pushWeakTable(L, kTimelineOwners, "kv");
    lua_pushvalue(L, timeline);
    lua_pushvalue(L, owner);
    lua_rawset(L, -3);
    lua_pop(L, 1);
}

// The function of an item belongs to the owner of its timeline, like the callbacks of the timeline, so a function that refers to the owner never keeps it alive.
std::function<void()> TweenBinding::makeCall(lua_State* L, int timeline, int index) {
    lua::Owners::pushWeakTable(L, kTimelineOwners, "kv");
    lua_pushvalue(L, timeline);
    const int owner = lua_rawget(L, -2) == LUA_TNIL ? 0 : lua_gettop(L);
    auto function = std::make_shared<lua::Owners::Function>(L, index, owner);
    lua_pop(L, 2);

    lua_State* main = lua::Runtime::getMainThread(L);
    return [function, main] { call(*function, main); };
}

// Places an item at the end of the timeline: a tween or timeline handle, a number of seconds to wait or a function to call.
int TweenBinding::timelineAppend(lua_State* L) {
    haylen::core::Timeline& target = checkTimeline(L, 1);
    if (lua_type(L, 2) == LUA_TNUMBER) {
        target.appendInterval(lua::Stack::read<float>(L, 2));
    } else if (lua_isfunction(L, 2)) {
        target.appendCall(makeCall(L, 1, 2));
    } else {
        target.append(check(L, 2));
    }

    lua_settop(L, 1);
    return 1;
}

int TweenBinding::timelineJoin(lua_State* L) {
    haylen::core::Timeline& target = checkTimeline(L, 1);
    if (lua_isfunction(L, 2)) {
        target.joinCall(makeCall(L, 1, 2));
    } else {
        target.join(check(L, 2));
    }

    lua_settop(L, 1);
    return 1;
}

// Places an item at seconds or at a label: a tween or timeline handle or a function to call.
int TweenBinding::timelineInsert(lua_State* L) {
    haylen::core::Timeline& target = checkTimeline(L, 1);
    const float time = lua_type(L, 2) == LUA_TSTRING ? target.getLabelTime(lua::Stack::read<std::string_view>(L, 2)) : lua::Stack::read<float>(L, 2);
    if (lua_isfunction(L, 3)) {
        target.insertCall(time, makeCall(L, 1, 3));
    } else {
        target.insert(time, check(L, 3));
    }

    lua_settop(L, 1);
    return 1;
}

int TweenBinding::timelineAddLabel(lua_State* L) {
    haylen::core::Timeline& target = checkTimeline(L, 1);
    std::string name = lua::Stack::read<std::string>(L, 2);
    if (lua_isnoneornil(L, 3)) {
        target.addLabel(std::move(name));
    } else {
        target.addLabel(std::move(name), lua::Stack::read<float>(L, 3));
    }

    lua_settop(L, 1);
    return 1;
}

int TweenBinding::timelineSize(lua_State* L) {
    lua::Stack::push(L, checkTimeline(L, 1).size());
    return 1;
}

template <typename T> void TweenBinding::installHandle(lua_State* L, bool withTimeline) {
    lua::ClassBuilder<T> builder(L);
    builder.function("play", &lua::Binding::native<&handlePlay>).function("pause", &lua::Binding::native<&handlePause>).function("resume", &lua::Binding::native<&handleResume>).function("restart", &lua::Binding::native<&handleRestart>).function("reverse", &lua::Binding::native<&handleReverse>).function("seek", &lua::Binding::native<&handleSeek>).function("complete", &lua::Binding::native<&handleComplete>).function("cancel", &lua::Binding::native<&handleCancel>).function("waitAsync", &lua::Binding::native<&handleWaitAsync>);
    builder.property("alive", &lua::Binding::native<&handleAlive>).property("playing", &lua::Binding::native<&handlePlaying>).property("paused", &lua::Binding::native<&handlePaused>).property("reversed", &lua::Binding::native<&handleReversed>).property("completed", &lua::Binding::native<&handleCompleted>).property("progress", &lua::Binding::native<&handleProgress>, &lua::Binding::native<&handleSetProgress>).property("time", &lua::Binding::native<&handleTime>, &lua::Binding::native<&handleSetTime>).property("timeScale", &lua::Binding::native<&handleTimeScale>, &lua::Binding::native<&handleSetTimeScale>).property("duration", &lua::Binding::native<&handleDuration>).property("totalDuration", &lua::Binding::native<&handleTotalDuration>).property("delay", &lua::Binding::native<&handleDelay>).property("tag", &lua::Binding::native<&handleTag>);

    if (withTimeline) {
        builder.function("append", &lua::Binding::native<&timelineAppend>).function("join", &lua::Binding::native<&timelineJoin>).function("insert", &lua::Binding::native<&timelineInsert>).function("addLabel", &lua::Binding::native<&timelineAddLabel>).property("size", &lua::Binding::native<&timelineSize>);
    }

    builder.install();
}

void TweenBinding::install(lua_State* L) {
    installHandle<haylen::core::Tween>(L, false);
    installHandle<haylen::core::Timeline>(L, true);
    lua::ClassBuilder<StepTween>(L).function("cancel", &lua::Binding::native<&stepCancel>).property("paused", &lua::Binding::native<&stepPaused>, &lua::Binding::native<&stepSetPaused>).property("active", &lua::Binding::native<&stepActive>).install();
    lua::ClassBuilder<haylen::core::TweenScheduler>(L).function("to", &lua::Binding::native<&schedulerTo>).function("from", &lua::Binding::native<&schedulerFrom>).function("by", &lua::Binding::native<&schedulerBy>).function("fromTo", &lua::Binding::native<&schedulerFromTo>).function("advance", &lua::Binding::native<&schedulerAdvance>).property("size", &lua::Binding::native<&schedulerSize>).install();
    lua::SnapshotSubjects::add<haylen::core::TweenScheduler>(L);
    lua::Binding::preload(L, "haylen.tween", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
