#include "haylen/debug/StatsDisplay.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <utility>

#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Monitor.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/debug/Stats.hpp"
#include "haylen/graphics/ScreenCanvas.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::debug {

std::vector<std::string> StatsDisplay::getDefaultItems() {
    return {"frameRate", "drawCalls", "geometry"};
}

bool StatsDisplay::isShowing(std::string_view item) const noexcept {
    return std::ranges::find(items, item) != items.end();
}

void StatsDisplay::setShowing(std::string_view item, bool value) {
    if (isShowing(item) == value) {
        return;
    }

    if (value) {
        items.emplace_back(item);
    } else {
        std::erase(items, item);
    }

    itemsChanged = true;
}

void StatsDisplay::setItems(std::vector<std::string> value) {
    itemsChanged = itemsChanged || value != items;
    items = std::move(value);
}

std::uint64_t StatsDisplay::countAlive(std::string_view counter) {
    const std::optional<ObjectCounter::Snapshot> found = ObjectCounter::find(counter);
    return found ? found->alive : 0;
}

// The strings keep their capacity, so the numbers format in place, and the monitors are read into storage that the display keeps while it lets go of the monitors themselves, which hold the functions of the app that sample them.
void StatsDisplay::format(core::Engine& engine, const Counters& rendering) {
    engine.getService<DebugPlugin>().readMonitors(monitors);
    if (lines.size() < items.size()) {
        lines.resize(items.size());
    }

    lineCount = items.size();
    for (std::size_t index = 0; index < items.size(); ++index) {
        std::string& line = lines[index];
        line.clear();
        if (const std::optional<Item> item = core::EnumNames<Item>::fromName(items[index])) {
            formatItem(engine, rendering, *item, line);
        } else {
            formatMonitor(items[index], line);
        }
    }

    monitors.clear();
}

void StatsDisplay::formatItem(core::Engine& engine, const Counters& rendering, Item item, std::string& line) {
    const auto out = std::back_inserter(line);
    switch (item) {
    case Item::FrameRate:
        std::format_to(out, "FPS {:.1f}, frame {:.2f} ms", engine.getProfiler().getFramesPerSecond(), engine.getProfiler().getLastFrameTime() * 1000.0);
        break;
    case Item::DrawCalls:
        std::format_to(out, "Draw calls {}, passes {}", rendering.get("drawCalls"), rendering.get("passes"));
        break;
    case Item::Geometry:
        std::format_to(out, "Vertices {}, instances {}", rendering.get("vertices"), rendering.get("instances"));
        break;
    case Item::Memory: {
        const std::optional<ObjectCounter::Snapshot> textures = ObjectCounter::find("Texture");
        const double scripts = static_cast<double>(engine.getService<DebugPlugin>().getScriptMemory()) / (1024.0 * 1024.0);
        std::format_to(out, "Scripts {:.1f} MB, textures {:.1f} MB", scripts, textures ? static_cast<double>(textures->bytes) / (1024.0 * 1024.0) : 0.0);
        break;
    }
    case Item::Counters:
        std::format_to(out, "Scenes {}, tweens {}, timers {}", Stats::countScenes(engine), Stats::countTweens(engine), Stats::countTimers(engine));
        break;
    case Item::Physics2D:
        std::format_to(out, "Bodies 2D {}, contacts 2D {}", countAlive("PhysicsBody2D"), countAlive("PhysicsContact2D"));
        break;
    case Item::Physics3D:
        std::format_to(out, "Bodies 3D {}", countAlive("PhysicsBody3D"));
        break;
    case Item::Particles2D:
        std::format_to(out, "Particles 2D {}", countAlive("Particle"));
        break;
    case Item::Audio: {
        const auto mixer = engine.findClient<audio::MixerClient>();
        std::format_to(out, "Voices {}", mixer.isPresent() ? mixer.getVoiceCount() : 0);
        break;
    }
    }
}

// A monitor shows its name and its last value as the statistics window does.
void StatsDisplay::formatMonitor(std::string_view name, std::string& line) const {
    const auto found = std::ranges::find_if(monitors, [name](const std::shared_ptr<Monitor>& monitor) { return monitor->getName() == name; });
    if (found == monitors.end()) {
        std::format_to(std::back_inserter(line), "No monitor \"{}\"", name);
        return;
    }

    std::format_to(std::back_inserter(line), "{} {:.3g}", name, (*found)->getValue());
}

void StatsDisplay::drawCompact(core::Engine& engine, const Counters& rendering) {
    const core::FrameClock& clock = engine.getClock();
    const bool drewLastFrame = clock.getFrameIndex() == drawnFrame + 1 && !std::exchange(itemsChanged, false);
    sinceRefresh = drewLastFrame ? sinceRefresh + clock.getUnscaledDelta() : kRefreshSeconds;
    drawnFrame = clock.getFrameIndex();

    if (sinceRefresh >= kRefreshSeconds) {
        sinceRefresh = 0.0;
        format(engine, rendering);
    }

    if (lineCount == 0) {
        return;
    }

    graphics::ScreenCanvas& canvas = engine.getScreenCanvas();
    text::FontFamily& family = *engine.getService<text::FontLibrary>().getEngineFamily();
    const float unit = engine.getWindow().getPixelDensity() / engine.getService<graphics::Viewport>().getPixelsPerUnit().y;
    const text::Style style{.size = kTextSize * unit, .color = math::Color::fromHex(0xFFE8F0FFU)};
    float width = 0.0F;
    for (std::size_t index = 0; index < lineCount; ++index) {
        width = std::max(width, family.measure(lines[index], style).x);
    }

    const float padding = kPadding * unit;
    const float lineHeight = family.getFaces().regular->getLineHeight(style.size);
    const math::Rect2D safe = engine.getService<graphics::Viewport>().getSafeRect();
    const math::Vec2 size{width + padding * 2.0F, lineHeight * static_cast<float>(lineCount) + padding * 2.0F};
    const math::Rect2D panel{safe.x + kMargin * unit, safe.getBottom() - kMargin * unit - size.y, size.x, size.y};

    // The highest canvas order keeps the display above every canvas of the app.
    canvas.begin({.order = std::numeric_limits<int>::max()});
    canvas.drawRect(panel, math::Color::fromHex(0xC00B0F18U));

    for (std::size_t index = 0; index < lineCount; ++index) {
        canvas.drawText(family, lines[index], {panel.x + padding, panel.y + padding + lineHeight * static_cast<float>(index)}, style);
    }
}

} // namespace haylen::debug
