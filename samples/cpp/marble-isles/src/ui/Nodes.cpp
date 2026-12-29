#include "ui/Nodes.hpp"

#include <format>
#include <utility>

namespace marble {

using haylen::core::Json;

Json Nodes::text(std::string_view key, const Json& arguments) {
    Json words{{"key", key}};
    if (!arguments.is_null()) {
        words["arguments"] = arguments;
    }

    return words;
}

Json Nodes::button(std::string_view id, std::string_view key, std::string_view variant) {
    return {{"kind", "button"}, {"id", id}, {"text", text(key)}, {"variant", variant}, {"align", "stretch"}};
}

Json Nodes::iconButton(std::string_view id, std::string_view icon, std::string_view key) {
    return {{"kind", "button"}, {"id", id}, {"icon", std::format("ui/icons/{}.webp", icon)}, {"iconColor", false}, {"variant", "icon"}, {"accessibilityLabel", text(key)}};
}

Json Nodes::icon(std::string_view name, float size) {
    return {{"kind", "image"}, {"image", std::format("ui/icons/{}.webp", name)}, {"width", size}, {"height", size}, {"align", "center"}};
}

Json Nodes::label(const Json& text, std::string_view font, std::string_view color) {
    return {{"kind", "label"}, {"text", text}, {"font", font}, {"color", color}, {"textAlign", "center"}, {"align", "center"}};
}

Json Nodes::caption(std::string_view id, std::string_view font) {
    return with(label("", font, "onAccent"), {{"id", id}, {"outline", "#FF1E1B33"}, {"outlineWidth", 4}, {"pointer", "none"}});
}

Json Nodes::row(float gap, std::vector<Json> children) {
    return {{"kind", "row"}, {"gap", gap}, {"alignItems", "center"}, {"children", std::move(children)}};
}

Json Nodes::column(float gap, std::vector<Json> children) {
    return {{"kind", "column"}, {"gap", gap}, {"children", std::move(children)}};
}

Json Nodes::card(float width, float gap, std::vector<Json> children) {
    const Json panel{{"kind", "panel"}, {"width", width}, {"align", "center"}, {"gap", gap}, {"children", std::move(children)}};
    return with(column(0.0F, {panel}), {{"align", "stretch"}, {"justify", "center"}});
}

Json Nodes::with(Json node, const Json& properties) {
    node.update(properties);
    return node;
}

std::string Nodes::formatTime(float seconds) {
    const int tenths = static_cast<int>(seconds * 10.0F);
    return std::format("{}:{:02}.{}", tenths / 600, tenths / 10 % 60, tenths % 10);
}

} // namespace marble
