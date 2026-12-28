#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace marble {

// The nodes that the pages share, so every button and every panel of the game looks and sounds the same.
class Nodes final {
  public:
    using Json = haylen::core::Json;

    // The words of `content/locale` under a key, which change with the language, with the arguments that they show.
    [[nodiscard]] static Json text(std::string_view key, const Json& arguments = nullptr);

    [[nodiscard]] static Json button(std::string_view id, std::string_view key, std::string_view variant = "default");
    [[nodiscard]] static Json iconButton(std::string_view id, std::string_view icon, std::string_view key);
    [[nodiscard]] static Json icon(std::string_view name, float size);
    [[nodiscard]] static Json label(const Json& text, std::string_view font, std::string_view color = "text");

    // Letters with a dark outline, which read over the bright world.
    [[nodiscard]] static Json caption(std::string_view id, std::string_view font);
    [[nodiscard]] static Json row(float gap, std::vector<Json> children);
    [[nodiscard]] static Json column(float gap, std::vector<Json> children);

    // A card of a width in the middle of the screen, which every dialog draws itself on.
    [[nodiscard]] static Json card(float width, float gap, std::vector<Json> children);

    // A node with more properties, or with others in their place.
    [[nodiscard]] static Json with(Json node, const Json& properties);

    // Minutes, seconds and tenths, such as `0:39.2`.
    [[nodiscard]] static std::string formatTime(float seconds);
};

} // namespace marble
