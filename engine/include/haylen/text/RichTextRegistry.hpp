#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/NamedStack.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Effect.hpp"

namespace haylen::text {

// The names rich text markup refers to across an app: the effects that tags such as `[wave]` run, with the built-in effects always there under the full names of `core::BuiltInName` too, such as `[haylen.wave]`, and the icons of `[icon=name]`, such as input prompts.
class RichTextRegistry final {
  public:
    // An image region shown inline by `[icon=name]`. An icon without a size is as tall as the text and keeps the shape of its region, as one with a single side does.
    struct Icon {
        graphics::Texture texture;
        math::Rect2D source{};
        math::Vec2 size{};
    };

    RichTextRegistry();

    // Adds an effect under a tag name until its owner ends or the connection that it returns ends. An effect of an app or a plugin answers its name before a built-in one, whose full name always means it, so an effect that the engine adds later breaks no app. Throws `std::invalid_argument` for a name of more than one word, one that a markup tag has, one that starts as the full names do and an effect without its function. The effect added last under a name answers, and the one before it answers again once that one leaves. Text whose markup names the effect takes the one that answers from its next frame on, and shows plain glyphs in the tag once none does.
    core::Connection addEffect(std::string name, Effect::Function effect, core::Lifetime owner = {});
    [[nodiscard]] const Effect::Function* findEffect(std::string_view name) const noexcept;

    // The names that markup writes for the effects, in their order, with the full name of a built-in effect whose name another one answers.
    [[nodiscard]] std::vector<std::string> getEffectNames() const;

    // Grows whenever a name starts or stops answering with an effect, so the text that names effects takes them again.
    [[nodiscard]] std::uint64_t getEffectRevision();

    // Adds an icon under a name until its owner ends or the connection that it returns ends. Throws `std::invalid_argument` for an empty name, a texture that is not valid and a source or a size that is negative or not finite. The icon added last under a name answers, and the one before it answers again once that one leaves. Text that showed an icon that left lays out again.
    core::Connection addIcon(std::string name, Icon icon, core::Lifetime owner = {});
    [[nodiscard]] const Icon* findIcon(std::string_view name) const noexcept;

    // Grows whenever a name starts or stops answering with an icon, so the text that shows icons lays out again.
    [[nodiscard]] std::uint64_t getIconRevision();

    // Forgets the effects and icons the app registered and keeps the built-in effects, which the engine does before the Lua state closes.
    void clear();

  private:
    const std::map<std::string, Effect::Function, std::less<>> builtInEffects;
    core::NamedStack<Effect::Function> effects;
    core::NamedStack<Icon> icons;
};

} // namespace haylen::text
