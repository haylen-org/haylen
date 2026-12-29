#pragma once

#include <array>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Timeline.hpp"
#include "haylen/core/Tween.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TweenScheduler.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantMath.hpp"
#include "haylen/lua/NativeProperty.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/tweens/TweensClient.hpp"
#include "runtime/Owners.hpp"
#include "toolkit/WeakReference.hpp"

struct lua_State;

namespace haylen::lua::core {

class ScriptedTrack;

// Installs `haylen.tween`: tweens of table fields and object properties, ready-made tweens, timelines and staggers, the `Tween` and `Timeline` handles that control them, and the `haylen.TweenScheduler` of a simulation, whose tweens run by the steps that the simulation advances and roll back with its snapshots. Properties of engine objects that their binding records as native tween without running Lua every frame.
class TweenBinding final {
  public:
    // The space that the option `colorSpace` of a tween blends colors in.
    enum class ColorSpace { Rgb, Hsv };

    // The handle of a tween of a scheduler, which cancels and pauses it through the connection of the tween.
    struct StepTween {
        haylen::core::Connection connection;
    };

    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 17> kCommonFields{"delay", "repeatCount", "loopMode", "repeatDelay", "timeScale", "tag", "owner", "processMode", "reducedMotion", "timeSource", "autoRemove", "paused", "onStart", "onUpdate", "onLoop", "onComplete", "onCancel"};
    static constexpr std::array<std::string_view, 6> kTweenFields{"ease", "overwrite", "speedBased", "angles", "integers", "colorSpace"};
    static constexpr std::array<std::string_view, 1> kTimelineFields{"onStep"};
    static constexpr std::array<std::string_view, 9> kStepFields{"delay", "repeatCount", "loopMode", "ease", "owner", "onComplete", "angles", "integers", "colorSpace"};
    static constexpr std::array<std::string_view, 3> kShapeFields{"interpolator", "motion", "motionParameters"};
    static constexpr std::array<std::string_view, 1> kEasingFields{"owner"};
    static constexpr std::array<std::string_view, 1> kCompletionFields{"callbacks"};
    static constexpr std::array<std::string_view, 2> kMotionFunctions{"evaluate", "distance"};
    static constexpr std::array<std::string_view, 1> kStaggerFields{"origin"};
    static constexpr std::array<std::string_view, 1> kFieldFields{"field"};
    static constexpr std::array<std::string_view, 2> kJumpFields{"power", "jumps"};
    static constexpr std::array<std::string_view, 4> kPathFields{"curved", "closed", "orient", "orientField"};
    static constexpr std::array<std::string_view, 3> kShakeFields{"vibrato", "randomness", "seed"};
    static constexpr std::array<std::string_view, 2> kPunchFields{"vibrato", "elasticity"};
    static constexpr std::array<std::string_view, 1> kBlinkFields{"hidden"};

    // The registry table that maps each timeline handle to its owner, holding neither of them.
    static constexpr const char* kTimelineOwners = "haylen.timelineOwners";

    // The tween being built from Lua, the scripted track that collects its fields without a native property, and the values to add after the main one.
    struct Builder {
        lua_State* state = nullptr;
        int target = 0;
        int options = 0;
        std::optional<lua::Options> fields{};
        haylen::core::PropertyTween* tween = nullptr;
        std::unique_ptr<ScriptedTrack> scripted{};
        std::vector<std::pair<std::vector<std::string>, haylen::core::TweenProperty>> pending{};
    };

    // A native property of a userdata target, or one component of a `Vec2`, a `Vec3` or a `Color` property.
    struct NativeField {
        void* storage = nullptr;
        const lua::NativeProperty* property = nullptr;
        int component = -1;
    };

    [[nodiscard]] static std::shared_ptr<haylen::core::Tween> check(lua_State* L, int index);
    [[nodiscard]] static haylen::core::Timeline& checkTimeline(lua_State* L, int index);
    static void pushHandle(lua_State* L, const std::shared_ptr<haylen::core::Tween>& tween);

    static void configure(lua_State* L, const std::optional<lua::Options>& fields, int options, int owner, haylen::core::Tween& tween);
    static void readCallbacks(lua_State* L, int options, int owner, haylen::core::Tween::Callbacks& callbacks);
    static void call(const lua::Owners::Function& function, lua_State* main);

    // Calls the function with one number, an integer for loop and step counts.
    template <typename Value> static void call(const lua::Owners::Function& function, lua_State* main, Value argument) {
        if (function.push(main)) {
            lua::Stack::push(main, argument);
            lua::Runtime::protectedCall(main, 1, 0);
        }
    }

    // Plays the tween through `haylen.tweens.Tweens`, ties it to its owner and pushes its handle. A tween of properties, which `property` names, takes the `overwrite` of its options.
    static void start(lua_State* L, const std::shared_ptr<haylen::core::Tween>& tween, const std::shared_ptr<haylen::core::PropertyTween>& property, const std::optional<lua::Options>& fields, int owner);
    [[nodiscard]] static haylen::tweens::TweensClient getClient(lua_State* L);

    [[nodiscard]] static std::shared_ptr<haylen::core::PropertyTween> createTween(lua_State* L, float length, const std::optional<lua::Options>& fields, int options, int owner);
    [[nodiscard]] static haylen::math::EasingCurve readEase(lua_State* L, int options, int owner);
    [[nodiscard]] static bool isListed(lua_State* L, int options, const char* list, std::string_view name);
    static void applyShape(lua_State* L, const std::optional<lua::Options>& fields, haylen::core::TweenProperty& property);
    [[nodiscard]] static haylen::core::VariantMath::Interpolation getInterpolation(lua_State* L, const std::optional<lua::Options>& fields, int options, std::string_view name, haylen::core::Variant::Kind kind);
    [[nodiscard]] static haylen::core::Variant readCurrent(Builder& builder, const std::vector<std::string>& names);
    [[nodiscard]] static haylen::core::Variant readLike(lua_State* L, int index, const haylen::core::Variant& current, std::string_view name);
    static void addProperty(Builder& builder, const std::vector<std::string>& names, haylen::core::TweenProperty property);
    static void finishTracks(Builder& builder);
    [[nodiscard]] static std::optional<std::vector<NativeField>> findNativeFields(lua_State* L, int target, const std::vector<std::string>& names);
    // The names of the components that a path reaches into, such as `x` of `position.x`, or none for a value without components.
    [[nodiscard]] static std::string_view componentsOf(lua::NativeProperty::Kind kind) noexcept;
    [[nodiscard]] static haylen::core::Variant readNativeField(const NativeField& field);
    [[nodiscard]] static haylen::core::Variant readNative(const std::vector<NativeField>& fields);
    [[nodiscard]] static bool writeNativeNumber(const NativeField& field, float number);
    [[nodiscard]] static bool writeNative(const std::vector<NativeField>& fields, const haylen::core::Variant& value);
    static void checkTarget(lua_State* L, int index);
    [[nodiscard]] static haylen::core::TweenProperty makeProperty(lua_State* L, haylen::core::TweenProperty::Mode mode, const std::string& name, const haylen::core::Variant& current, int ends);
    static int startValues(lua_State* L, haylen::core::TweenProperty::Mode mode);
    static int startStep(lua_State* L, haylen::core::TweenProperty::Mode mode);
    // The getter and the setter of the fields of the target at index, which run no Lua for native properties.
    [[nodiscard]] static haylen::core::PropertyTrack::Access accessFields(lua_State* L, int target, const std::vector<std::string>& names);
    [[nodiscard]] static haylen::core::Variant readFields(lua_State* main, const lua::WeakReference& target, const std::vector<std::vector<std::string>>& paths);
    [[nodiscard]] static bool writeFields(lua_State* main, const lua::WeakReference& target, const std::vector<std::vector<std::string>>& paths, const haylen::core::Variant& value);
    // Tells whether the field of the target holds a `Vec3`, as the `position` and the `scale` of an object of 3D do.
    [[nodiscard]] static bool isSolid(lua_State* L, int target, const char* field);
    [[nodiscard]] static haylen::core::Variant readUniform(lua_State* L, const haylen::core::Variant& current, std::string_view name);
    static void requireVector(const haylen::core::Variant& current, const char* kind);
    static void requireNumberOrVector(const haylen::core::Variant& current, const char* kind);
    static void rememberOwner(lua_State* L, int timeline, int owner);
    [[nodiscard]] static std::function<void()> makeCall(lua_State* L, int timeline, int index);

    [[nodiscard]] static std::vector<std::string> readFieldNames(lua_State* L, int options, std::vector<std::string> defaults);
    // Reads the list of points at index for a value of the kind of `current`, whose points leave `z` at 0 for a `Vec2`.
    [[nodiscard]] static std::vector<haylen::math::Vec3> readPoints(lua_State* L, int index, const haylen::core::Variant& current);
    [[nodiscard]] static haylen::core::Variant pointLike(const haylen::core::Variant& current, haylen::math::Vec3 point);

    // The fields that a ready-made tween animates without the option `field`: the ones of a target of 2D, or the field `solid` of a target that keeps a `Vec3` in it.
    struct Defaults {
        std::vector<std::string> flat;
        const char* solid = nullptr;
    };

    [[nodiscard]] static Defaults getPlaceFields();

    static int startReadyMade(lua_State* L, std::initializer_list<lua::Table::FieldNames> extra, Defaults defaults, const std::function<haylen::core::TweenProperty(Builder&, const haylen::core::Variant& current)>& make);

    static int to(lua_State* L);
    static int from(lua_State* L);
    static int by(lua_State* L);
    static int fromTo(lua_State* L);
    static int move(lua_State* L);
    static int scale(lua_State* L);
    static int rotate(lua_State* L);
    static int fade(lua_State* L);
    static int tint(lua_State* L);
    static int jump(lua_State* L);
    static int path(lua_State* L);
    static int bezier(lua_State* L);
    static int blink(lua_State* L);
    static int shake(lua_State* L);
    static int punch(lua_State* L);
    static int timeline(lua_State* L);
    static int stagger(lua_State* L);
    static int cancelTag(lua_State* L);
    [[nodiscard]] static haylen::core::Tween::Completion readCompletion(lua_State* L, int index);
    static int completeTag(lua_State* L);
    static int pauseTag(lua_State* L);
    static int resumeTag(lua_State* L);
    static int setTagTimeScale(lua_State* L);
    static int getTagTimeScale(lua_State* L);
    static int cancelTarget(lua_State* L);
    static int cancelAll(lua_State* L);
    static int size(lua_State* L);
    static int addEasing(lua_State* L);
    static int newScheduler(lua_State* L);
    static int schedulerTo(lua_State* L);
    static int schedulerFrom(lua_State* L);
    static int schedulerBy(lua_State* L);
    static int schedulerFromTo(lua_State* L);
    static int schedulerAdvance(lua_State* L);
    static int schedulerSize(lua_State* L);
    static int stepCancel(lua_State* L);
    static int stepPaused(lua_State* L);
    static int stepSetPaused(lua_State* L);
    static int stepActive(lua_State* L);
    static int addInterpolator(lua_State* L);
    static int addMotion(lua_State* L);
    static int open(lua_State* L);

    static int handlePlay(lua_State* L);
    static int handlePause(lua_State* L);
    static int handleResume(lua_State* L);
    static int handleRestart(lua_State* L);
    static int handleReverse(lua_State* L);
    static int handleSeek(lua_State* L);
    static int handleComplete(lua_State* L);
    static int handleCancel(lua_State* L);
    static int handleWaitAsync(lua_State* L);
    static int handleActive(lua_State* L);
    static int handlePlaying(lua_State* L);
    static int handlePaused(lua_State* L);
    static int handleReversed(lua_State* L);
    static int handleCompleted(lua_State* L);
    static int handleProgress(lua_State* L);
    static int handleSetProgress(lua_State* L);
    static int handleTime(lua_State* L);
    static int handleSetTime(lua_State* L);
    static int handleTimeScale(lua_State* L);
    static int handleSetTimeScale(lua_State* L);
    static int handleDuration(lua_State* L);
    static int handleTotalDuration(lua_State* L);
    static int handleDelay(lua_State* L);
    static int handleTag(lua_State* L);

    static int timelineAppend(lua_State* L);
    static int timelineJoin(lua_State* L);
    static int timelineInsert(lua_State* L);
    static int timelineAddLabel(lua_State* L);
    static int timelineSize(lua_State* L);

    template <typename T> static void installHandle(lua_State* L, bool withTimeline);
};

} // namespace haylen::lua::core

namespace haylen::lua {

template <> struct Type<lua::core::TweenBinding::StepTween> {
    static constexpr const char* kName = "haylen.StepTween";
    using Storage = lua::core::TweenBinding::StepTween;
};

template <> struct Type<haylen::core::TweenScheduler> {
    static constexpr const char* kName = "haylen.TweenScheduler";
    using Storage = haylen::core::TweenScheduler;
};

} // namespace haylen::lua

namespace haylen::core {

template <> struct EnumNames<haylen::lua::core::TweenBinding::ColorSpace> : EnumTable<haylen::lua::core::TweenBinding::ColorSpace> {
    static constexpr std::array<Entry, 2> kNames{{{"rgb", Value::Rgb}, {"hsv", Value::Hsv}}};
};

} // namespace haylen::core
