#pragma once

#include <lua.hpp>

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TweenProperty.hpp"
#include "haylen/core/TweenTrack.hpp"
#include "haylen/core/Variant.hpp"
#include "toolkit/WeakReference.hpp"

namespace haylen::lua::core {

// A tween track that writes fields of a Lua table or object by plain assignment: fields named by a path such as `position.x`, and pairs of number fields that together hold one `Vec2`, such as `x` and `y`. It holds the target weakly, its target is the lifetime of the target as an owner, which ends when the target is released or collected, and every read and write runs in one protected call per frame.
class ScriptedTrack final : public haylen::core::TweenTrack {
  public:
    // The parts of a field name such as `position.x`.
    using Path = std::vector<std::string>;

    ScriptedTrack(lua_State* L, int object);

    // Adds a value read from and written to one field, or to two number fields that hold a `Vec2`.
    void add(const std::vector<std::string>& names, haylen::core::TweenProperty property);

    // Reads the current value of the fields from the target at index.
    [[nodiscard]] static haylen::core::Variant read(lua_State* L, int object, const std::vector<Path>& paths);
    [[nodiscard]] static std::vector<Path> split(const std::vector<std::string>& names);

    // Writes a value to the fields of the target at index, a `Vec2` to two number fields.
    static void write(lua_State* L, int object, const std::vector<Path>& paths, const haylen::core::Variant& value);

    void begin() override;
    void render(float progress, int loops) override;
    [[nodiscard]] bool isAlive() const override;
    [[nodiscard]] float getDistance() const override;
    [[nodiscard]] const haylen::core::Lifetime& getTarget() const noexcept override {
        return lifetime;
    }
    [[nodiscard]] std::vector<std::string> getFields() const override;
    bool release(std::string_view field) override;

  private:
    struct Field {
        std::vector<std::string> names;
        std::vector<Path> paths;
        haylen::core::TweenProperty property;
        bool released = false;
    };

    static void pushPath(lua_State* L, int object, const Path& path);
    [[nodiscard]] static haylen::core::Variant toValue(lua_State* L, int index, const Path& path);
    static void writePath(lua_State* L, int object, const Path& path, const haylen::core::Variant& value);
    static void checkIndexable(lua_State* L, int index, const Path& path);
    [[nodiscard]] static std::string join(const Path& path);

    lua_State* state;
    lua::WeakReference target;
    haylen::core::Lifetime lifetime;
    std::vector<Field> fields;
};

} // namespace haylen::lua::core
