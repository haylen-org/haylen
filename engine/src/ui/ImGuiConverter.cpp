#include "haylen/ui/ImGuiConverter.hpp"

namespace haylen::ui {

ImVec2 ImGuiConverter::toImVec2(math::Vec2 value) noexcept {
    return {value.x, value.y};
}

ImVec4 ImGuiConverter::toImVec4(math::Color color) noexcept {
    return {color.r, color.g, color.b, color.a};
}

ImRect ImGuiConverter::toImRect(const math::Rect2D& rect) noexcept {
    return {rect.x, rect.y, rect.getRight(), rect.getBottom()};
}

math::Rect2D ImGuiConverter::toRect(const ImRect& rect) noexcept {
    return math::Rect2D::fromMinMax({rect.Min.x, rect.Min.y}, {rect.Max.x, rect.Max.y});
}

ImU32 ImGuiConverter::toImU32(math::Color color) noexcept {
    return ImGui::GetColorU32(toImVec4(color));
}

} // namespace haylen::ui
