#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/3d/graphics/Afterimage3D.hpp"
#include "haylen/3d/graphics/Ascii3D.hpp"
#include "haylen/3d/graphics/Blur3D.hpp"
#include "haylen/3d/graphics/ColorLook3D.hpp"
#include "haylen/3d/graphics/Crt3D.hpp"
#include "haylen/3d/graphics/EdgeLines3D.hpp"
#include "haylen/3d/graphics/EyeDome3D.hpp"
#include "haylen/3d/graphics/Glitch3D.hpp"
#include "haylen/3d/graphics/Halftone3D.hpp"
#include "haylen/3d/graphics/Mirror3D.hpp"
#include "haylen/3d/graphics/Pixelation3D.hpp"
#include "haylen/3d/graphics/Posterize3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/3d/PostEffects3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Afterimage3D> {
    static constexpr const char* kName = "haylen.Afterimage3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Afterimage3D>;
};

template <> struct Type<haylen::graphics3d::Ascii3D> {
    static constexpr const char* kName = "haylen.Ascii3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Ascii3D>;
};

template <> struct Type<haylen::graphics3d::Blur3D> {
    static constexpr const char* kName = "haylen.Blur3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Blur3D>;
};

template <> struct Type<haylen::graphics3d::ColorLook3D> {
    static constexpr const char* kName = "haylen.ColorLook3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ColorLook3D>;
};

template <> struct Type<haylen::graphics3d::Crt3D> {
    static constexpr const char* kName = "haylen.Crt3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Crt3D>;
};

template <> struct Type<haylen::graphics3d::EdgeLines3D> {
    static constexpr const char* kName = "haylen.EdgeLines3D";
    using Storage = std::shared_ptr<haylen::graphics3d::EdgeLines3D>;
};

template <> struct Type<haylen::graphics3d::EyeDome3D> {
    static constexpr const char* kName = "haylen.EyeDome3D";
    using Storage = std::shared_ptr<haylen::graphics3d::EyeDome3D>;
};

template <> struct Type<haylen::graphics3d::Glitch3D> {
    static constexpr const char* kName = "haylen.Glitch3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Glitch3D>;
};

template <> struct Type<haylen::graphics3d::Halftone3D> {
    static constexpr const char* kName = "haylen.Halftone3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Halftone3D>;
};

template <> struct Type<haylen::graphics3d::Mirror3D> {
    static constexpr const char* kName = "haylen.Mirror3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Mirror3D>;
};

template <> struct Type<haylen::graphics3d::Pixelation3D> {
    static constexpr const char* kName = "haylen.Pixelation3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Pixelation3D>;
};

template <> struct Type<haylen::graphics3d::Posterize3D> {
    static constexpr const char* kName = "haylen.Posterize3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Posterize3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `EdgeLines3D`, `EyeDome3D`, `Pixelation3D`, `Posterize3D`, `Halftone3D`, `Glitch3D`, `ColorLook3D`, `Mirror3D`, `Ascii3D`, `Crt3D`, `Blur3D` and `Afterimage3D` classes of `haylen.graphics3d`, the stylized effects of views with options of their own, which are their properties, that `addPostEffect` offers to cameras under a name. Each effect lists its options once, by the name that Lua gives them and their member.
class StyleEffects3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates an effect with its options, such as `newEdgeLines([options])`.
    template <typename Effect> static int create(lua_State* L) {
        const typename Effect::Options options = readOptions<Effect>(L, 1);
        haylen::core::Engine& engine = lua::Runtime::getEngine(L);
        lua::Userdata::emplace<Effect>(L, std::make_shared<Effect>(engine.getGraphics(), options));
        return 1;
    }

  private:
    static constexpr auto kEdgeLines3DFields = std::make_tuple(std::pair{"color", &haylen::graphics3d::EdgeLines3D::Options::color}, std::pair{"width", &haylen::graphics3d::EdgeLines3D::Options::width}, std::pair{"depth", &haylen::graphics3d::EdgeLines3D::Options::depth}, std::pair{"normal", &haylen::graphics3d::EdgeLines3D::Options::normal}, std::pair{"brightness", &haylen::graphics3d::EdgeLines3D::Options::brightness}, std::pair{"instances", &haylen::graphics3d::EdgeLines3D::Options::instances}, std::pair{"background", &haylen::graphics3d::EdgeLines3D::Options::background}, std::pair{"maxDistance", &haylen::graphics3d::EdgeLines3D::Options::maxDistance});
    static constexpr auto kEyeDome3DFields = std::make_tuple(std::pair{"strength", &haylen::graphics3d::EyeDome3D::Options::strength}, std::pair{"radius", &haylen::graphics3d::EyeDome3D::Options::radius});
    static constexpr auto kPixelation3DFields = std::make_tuple(std::pair{"size", &haylen::graphics3d::Pixelation3D::Options::size}, std::pair{"depthEdge", &haylen::graphics3d::Pixelation3D::Options::depthEdge}, std::pair{"normalEdge", &haylen::graphics3d::Pixelation3D::Options::normalEdge});
    static constexpr auto kPosterize3DFields = std::make_tuple(std::pair{"levels", &haylen::graphics3d::Posterize3D::Options::levels}, std::pair{"dither", &haylen::graphics3d::Posterize3D::Options::dither}, std::pair{"size", &haylen::graphics3d::Posterize3D::Options::size}, std::pair{"strength", &haylen::graphics3d::Posterize3D::Options::strength});
    static constexpr auto kHalftone3DFields = std::make_tuple(std::pair{"mode", &haylen::graphics3d::Halftone3D::Options::mode}, std::pair{"size", &haylen::graphics3d::Halftone3D::Options::size}, std::pair{"angle", &haylen::graphics3d::Halftone3D::Options::angle}, std::pair{"ink", &haylen::graphics3d::Halftone3D::Options::ink}, std::pair{"paper", &haylen::graphics3d::Halftone3D::Options::paper}, std::pair{"strength", &haylen::graphics3d::Halftone3D::Options::strength});
    static constexpr auto kGlitch3DFields = std::make_tuple(std::pair{"strength", &haylen::graphics3d::Glitch3D::Options::strength}, std::pair{"rate", &haylen::graphics3d::Glitch3D::Options::rate}, std::pair{"bandHeight", &haylen::graphics3d::Glitch3D::Options::bandHeight}, std::pair{"slip", &haylen::graphics3d::Glitch3D::Options::slip});
    static constexpr auto kColorLook3DFields = std::make_tuple(std::pair{"look", &haylen::graphics3d::ColorLook3D::Options::look}, std::pair{"strength", &haylen::graphics3d::ColorLook3D::Options::strength}, std::pair{"color", &haylen::graphics3d::ColorLook3D::Options::color}, std::pair{"fade", &haylen::graphics3d::ColorLook3D::Options::fade});
    static constexpr auto kMirror3DFields = std::make_tuple(std::pair{"mode", &haylen::graphics3d::Mirror3D::Options::mode}, std::pair{"wedges", &haylen::graphics3d::Mirror3D::Options::wedges}, std::pair{"angle", &haylen::graphics3d::Mirror3D::Options::angle}, std::pair{"center", &haylen::graphics3d::Mirror3D::Options::center});
    static constexpr auto kAscii3DFields = std::make_tuple(std::pair{"size", &haylen::graphics3d::Ascii3D::Options::size}, std::pair{"colored", &haylen::graphics3d::Ascii3D::Options::colored}, std::pair{"ink", &haylen::graphics3d::Ascii3D::Options::ink}, std::pair{"paper", &haylen::graphics3d::Ascii3D::Options::paper}, std::pair{"strength", &haylen::graphics3d::Ascii3D::Options::strength}, std::pair{"glyphs", &haylen::graphics3d::Ascii3D::Options::glyphs}, std::pair{"glyphCount", &haylen::graphics3d::Ascii3D::Options::glyphCount});
    static constexpr auto kCrt3DFields = std::make_tuple(std::pair{"scanlines", &haylen::graphics3d::Crt3D::Options::scanlines}, std::pair{"lineHeight", &haylen::graphics3d::Crt3D::Options::lineHeight}, std::pair{"phosphors", &haylen::graphics3d::Crt3D::Options::phosphors}, std::pair{"phosphorWidth", &haylen::graphics3d::Crt3D::Options::phosphorWidth}, std::pair{"curvature", &haylen::graphics3d::Crt3D::Options::curvature}, std::pair{"corners", &haylen::graphics3d::Crt3D::Options::corners});
    static constexpr auto kBlur3DFields = std::make_tuple(std::pair{"mode", &haylen::graphics3d::Blur3D::Options::mode}, std::pair{"radius", &haylen::graphics3d::Blur3D::Options::radius}, std::pair{"tolerance", &haylen::graphics3d::Blur3D::Options::tolerance});
    static constexpr auto kAfterimage3DFields = std::make_tuple(std::pair{"persistence", &haylen::graphics3d::Afterimage3D::Options::persistence});

    // The list of the options of an effect.
    template <typename Effect> [[nodiscard]] static constexpr const auto& getFields() noexcept {
        if constexpr (std::is_same_v<Effect, haylen::graphics3d::EdgeLines3D>) {
            return kEdgeLines3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::EyeDome3D>) {
            return kEyeDome3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Pixelation3D>) {
            return kPixelation3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Posterize3D>) {
            return kPosterize3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Halftone3D>) {
            return kHalftone3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Glitch3D>) {
            return kGlitch3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::ColorLook3D>) {
            return kColorLook3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Mirror3D>) {
            return kMirror3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Ascii3D>) {
            return kAscii3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Crt3D>) {
            return kCrt3DFields;
        } else if constexpr (std::is_same_v<Effect, haylen::graphics3d::Blur3D>) {
            return kBlur3DFields;
        } else {
            static_assert(std::is_same_v<Effect, haylen::graphics3d::Afterimage3D>);
            return kAfterimage3DFields;
        }
    }

    template <typename Effect> static constexpr std::size_t kFieldCount = std::tuple_size_v<std::remove_cvref_t<decltype(getFields<Effect>())>>;

    // Reads the options of an effect from the table at the index, or the defaults for `nil`, as its `new` function and the settings of `camera.post` take them, and pushes them as that table.
    template <typename Effect> [[nodiscard]] static typename Effect::Options readOptions(lua_State* L, int index) {
        typename Effect::Options options;
        if (lua_isnoneornil(L, index)) {
            return options;
        }

        luaL_checktype(L, index, LUA_TTABLE);
        const auto name = [](const auto&... field) { return std::array<std::string_view, sizeof...(field)>{field.first...}; };
        const std::array<std::string_view, kFieldCount<Effect>> names = std::apply(name, getFields<Effect>());
        const lua::Options fields(L, index, {names});
        std::apply([&](const auto&... field) { (fields.read(field.first, options.*field.second), ...); }, getFields<Effect>());
        return options;
    }

    template <typename Effect> static void pushOptions(lua_State* L, const typename Effect::Options& options) {
        lua_createtable(L, 0, static_cast<int>(kFieldCount<Effect>));
        // clang-format off
        const auto set = [&](const char* name, const auto& value) {
            pushValue(L, value);
            lua_setfield(L, -2, name);
        };
        // clang-format on
        std::apply([&](const auto&... field) { (set(field.first, options.*field.second), ...); }, getFields<Effect>());
    }

    // An option without its texture is `nil` in Lua.
    template <typename Value> static void pushValue(lua_State* L, const Value& value) {
        if constexpr (std::is_same_v<Value, haylen::graphics::Texture>) {
            if (!value.isValid()) {
                lua_pushnil(L);
                return;
            }
        }

        lua::Stack::push(L, value);
    }

    template <typename Effect, std::size_t Index> static int getOption(lua_State* L) {
        pushValue(L, lua::Userdata::check<Effect>(L, 1).getOptions().*std::get<Index>(getFields<Effect>()).second);
        return 1;
    }

    template <typename Effect, std::size_t Index> static int setOption(lua_State* L) {
        Effect& effect = lua::Userdata::check<Effect>(L, 1);
        typename Effect::Options options = effect.getOptions();
        auto& value = options.*std::get<Index>(getFields<Effect>()).second;
        using Value = std::remove_cvref_t<decltype(value)>;
        if constexpr (std::is_same_v<Value, haylen::graphics::Texture>) {
            value = lua_isnil(L, 3) ? Value() : lua::Stack::read<Value>(L, 3);
        } else {
            value = lua::Stack::read<Value>(L, 3);
        }

        effect.setOptions(options);
        return 0;
    }

    template <typename Effect, std::size_t... Index> static void addProperties(lua::ClassBuilder<Effect>& type, std::index_sequence<Index...>) {
        (type.property(std::get<Index>(getFields<Effect>()).first, &lua::Binding::native<&getOption<Effect, Index>>, &lua::Binding::native<&setOption<Effect, Index>>), ...);
    }

    template <typename Effect> static void add(lua_State* L) {
        lua::PostEffects3D::add<Effect, typename Effect::Options, &readOptions<Effect>, &pushOptions<Effect>>(L);
        lua::ClassBuilder<Effect> type(L);
        addProperties<Effect>(type, std::make_index_sequence<kFieldCount<Effect>>());
        type.function("support", &lua::Binding::native<&ViewEffect3DBinding::support<Effect>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Effect>>).install();
    }
};

} // namespace haylen::lua::graphics3d
