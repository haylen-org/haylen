#include "runtime/web/AccessibilitySettings.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/core/Json.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::web {

AccessibilitySettings::AccessibilitySettings() : SystemObserver("accessibilitySettings") {}

// The default font size of the browser grows text of every size alike, and the browser tells nothing about screen readers, so the page never reports one.
void AccessibilitySettings::report(double textScale, bool reducedMotion, bool highContrast, bool reducedTransparency, std::string_view forcedColors) {
    const TextCurve textCurve = TextCurve::uniform(static_cast<float>(textScale));
    std::optional<SystemColors> colors;
    if (!forcedColors.empty()) {
        const core::Json values = core::Json::parse(forcedColors);
        colors.emplace();
        for (std::size_t index = 0; index < SystemColors::kRoleCount; ++index) {
            colors->set(static_cast<SystemColors::Role>(index), math::Color::fromHex(values.at(index).get<std::uint32_t>()));
        }
    }

    Process::getCurrent().getSystemState().reportAccessibilitySettings({.textScale = textCurve.getFactor(), .textCurve = textCurve, .reducedMotion = reducedMotion, .highContrast = highContrast, .reducedTransparency = reducedTransparency, .screenReader = false, .forcedColors = colors});
}

} // namespace haylen::platform::web
