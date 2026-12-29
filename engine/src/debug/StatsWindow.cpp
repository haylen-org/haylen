#include "debug/StatsWindow.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

#include "debug/ByteText.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Profiler.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "ui/components/choices/Toggle.hpp"

namespace haylen::debug {

bool StatsWindow::isShown() const {
    return debug.getStatsMode() == StatsDisplay::Mode::Full;
}

void StatsWindow::close() {
    debug.setStatsMode(StatsDisplay::Mode::Off);
}

std::string_view StatsWindow::getLevelColor(core::Log::Level level) noexcept {
    switch (level) {
    case core::Log::Level::Debug:
        return "textMuted";
    case core::Log::Level::Warning:
        return "warningText";
    case core::Log::Level::Error:
        return "dangerText";
    case core::Log::Level::Info:
        break;
    }

    return "text";
}

const std::string& StatsWindow::formatBytes(std::size_t slot, std::int64_t value) {
    std::string& text = bytes[slot];
    text.clear();
    ByteText::append(text, value);
    return text;
}

std::string_view StatsWindow::formatId(std::string_view prefix, std::size_t index) {
    idBuffer.assign(prefix);
    std::format_to(std::back_inserter(idBuffer), "{}", index);
    return idBuffer;
}

std::size_t StatsWindow::countStale(const std::vector<core::EventBus::Topic>& topics) noexcept {
    return static_cast<std::size_t>(std::ranges::count_if(topics, [](const core::EventBus::Topic& topic) { return topic.stale > 0; }));
}

// A table whose first column takes the room that the others leave and whose other columns hold numbers.
core::Json StatsWindow::makeGrid(std::string_view id, float height, std::initializer_list<std::string_view> columns) {
    core::Json described = core::Json::array();
    for (const std::string_view column : columns) {
        core::Json entry{{"key", "c" + std::to_string(described.size())}, {"text", column}};
        if (!described.empty()) {
            entry["align"] = "end";
        }

        described.push_back(std::move(entry));
    }

    return {{"kind", "haylen.dataGrid"}, {"id", id}, {"height", height}, {"columns", std::move(described)}};
}

core::Json StatsWindow::buildBody() {
    texts.clear();
    visibility.clear();
    shownHistory.clear();
    shownDrawings.clear();
    shownChecks.clear();
    shownPools.clear();
    shownFractions.clear();
    shownMonitors.clear();
    shownMonitorValues.clear();
    shownLog.clear();
    connected = nullptr;

    const auto label = [](std::string_view id) { return core::Json{{"kind", "haylen.label"}, {"id", id}, {"text", ""}}; };
    const auto column = [](std::string_view id, core::Json children) { return core::Json{{"kind", "haylen.column"}, {"id", id}, {"children", std::move(children)}}; };

    core::Json items = core::Json::array();
    for (const Section& section : kSections) {
        items.push_back({{"id", section.id}, {"text", section.text}});
    }

    // clang-format off
    const core::Json sections = core::Json::array({
        makeGrid("profiler", kTableHeight, {"Scope", "Time in ms", "Calls"}),
        column("scenesSection", core::Json::array({label("noScenes"), makeGrid("scenes", kTableHeight, {"Scene", "State", "Mode", "Transparent"})})),
        column("drawingsSection", core::Json::array({{{"kind", "haylen.label"}, {"text", kDrawingsHint}, {"color", "textMuted"}}, column("drawings", core::Json::array())})),
        makeGrid("rendering", kTableHeight, {"Counter", "Value"}),
        column("layoutSection", core::Json::array({label("layoutWork"), label("layoutRoots")})),
        column("resourcesSection", core::Json::array({label("memory"), label("trackedMemory"), label("counts"), label("assets"), label("voices"), label("bodies"), column("pools", core::Json::array())})),
        column("contentSection", core::Json::array({label("contentRelease"), label("contentReads"), label("contentShards"), label("contentStore"), label("contentDownloads"), label("contentReuse")})),
        makeGrid("objects", kTableHeight, {"Type", "Alive", "Created", "Destroyed", "Memory"}),
        column("topicsSection", core::Json::array({makeGrid("events", kTableHeight, {"Event", "Listeners", "Emits", "Owner gone"}), makeGrid("signals", kTableHeight, {"Signal", "Listeners", "Emits", "Owner gone"})})),
        column("monitors", core::Json::array()),
        column("log", core::Json::array()),
    });
    const core::Json frames{{"kind", "haylen.chart"}, {"id", "frames"}, {"height", kChartHeight}, {"min", 0.0}, {"max", kFrameChartMaximum}, {"series", core::Json::array({{{"id", "frames"}, {"values", core::Json::array()}}})}};
    return core::Json::array({
        label("frame"), label("frameDetail"), frames, label("eventLoop"), label("stale"),
        {{"kind", "haylen.accordion"}, {"id", "sections"}, {"multiple", true}, {"items", items}, {"expanded", core::Json::array({"profiler", "scenes", "drawings", "rendering", "layout", "resources", "monitors", "log"})}, {"children", sections}},
    });
    // clang-format on
}

// The tables of a body that the window built show the rows of sources of their own.
void StatsWindow::connect(ui::Gui& gui) {
    for (Table& table : tables) {
        table.rows = std::make_shared<ui::CollectionItems>();
        table.shown.clear();
        gui.getCollection(table.id).setSource(table.rows);
    }

    connected = &gui;
}

void StatsWindow::showText(ui::Gui& gui, std::string_view id, std::string_view text, std::string_view color) {
    auto found = texts.find(id);
    if (found == texts.end()) {
        found = texts.emplace(std::string(id), Shown{.text = std::string(text), .color = std::string(color)}).first;
    } else if (found->second.text == text && found->second.color == color) {
        return;
    }

    found->second.text.assign(text);
    found->second.color.assign(color);
    core::Json changes{{"text", text}, {"visible", !text.empty()}};
    if (!color.empty()) {
        changes["color"] = color;
    }

    gui.set(id, changes);
}

void StatsWindow::forgetTexts(std::string_view prefix) {
    std::erase_if(texts, [prefix](const auto& entry) { return entry.first.starts_with(prefix); });
}

void StatsWindow::showVisible(ui::Gui& gui, std::string_view id, bool visible) {
    auto found = visibility.find(id);
    if (found == visibility.end()) {
        found = visibility.emplace(std::string(id), !visible).first;
    }

    if (found->second != visible) {
        found->second = visible;
        gui.set(id, {{"visible", visible}});
    }
}

std::span<std::string> StatsWindow::addRow(Table& table) {
    const std::size_t first = table.used * table.columns;
    if (table.cells.size() < first + table.columns) {
        table.cells.resize(first + table.columns);
    }

    ++table.used;
    const std::span<std::string> row(table.cells.data() + first, table.columns);
    for (std::string& cell : row) {
        cell.clear();
    }

    return row;
}

// Each row takes its place as its id, and its cells hold their text.
void StatsWindow::showRows(Table& table) {
    const std::size_t count = table.used * table.columns;
    table.used = 0;
    if (table.shown.size() == count && std::equal(table.shown.begin(), table.shown.end(), table.cells.begin())) {
        return;
    }

    std::vector<ui::CollectionItems::Item> rows(count / table.columns);
    for (std::size_t row = 0; row < rows.size(); ++row) {
        rows[row].id = std::to_string(row);
        for (std::size_t column = 0; column < table.columns; ++column) {
            rows[row].fields["c" + std::to_string(column)] = table.cells[row * table.columns + column];
        }
    }

    table.rows->assign(std::move(rows));
    table.shown.assign(table.cells.begin(), table.cells.begin() + static_cast<std::ptrdiff_t>(count));
}

// Every update reads the statistics of this frame, and the listeners whose owner died stay connected until their topic emits again, so the warning shows even while their section is closed.
void StatsWindow::update(ui::Gui& gui, double) {
    if (connected != &gui) {
        connect(gui);
    }

    debug.updateStats(owner, stats);
    owner.getProfiler().readFrameHistory(history);
    debug.readMonitors(monitors);
    debug.readRecentLog(log);
    owner.getEvents().readTopics(events);
    debug.readScriptSignals(signals);

    updateFrame(gui);
    updateProfiler();
    updateScenes(gui);
    updateDrawings(gui);
    updateRendering();
    updateLayout(gui);
    updateResources(gui);
    updatePools(gui);
    updateContent(gui);
    updateObjects();
    updateTopics(gui);
    updateMonitors(gui);
    updateLog(gui);

    for (Table& table : tables) {
        showRows(table);
    }

    // The monitors hold the functions of the app that sample them, so the window lets go of them before the Lua state can close, while their vector keeps its storage.
    monitors.clear();
}

void StatsWindow::hear(ui::Gui&, const ui::NodeEvent& event) {
    const ui::Toggle::Changed* changed = event.as<ui::Toggle::Changed>();
    if (changed == nullptr || !event.getId().starts_with(kDrawingPrefix)) {
        return;
    }

    const std::size_t index = static_cast<std::size_t>(std::stoul(event.getId().substr(kDrawingPrefix.size())));
    if (index < shownDrawings.size()) {
        debug.setDrawing(shownDrawings[index], changed->checked);
    }
}

void StatsWindow::updateFrame(ui::Gui& gui) {
    const Stats::Frame& frame = stats.frame;
    showText(gui, "frame", formatLine("{:.0f} FPS, {:.2f} ms average, {:.2f} ms last frame", frame.fps, frame.average * 1000.0, frame.time * 1000.0));
    showText(gui, "frameDetail", formatLine("Fastest {:.2f} ms, slowest {:.2f} ms, 1% low {:.2f} ms, {} fixed steps, {:.2f} ms of game time dropped", frame.min * 1000.0, frame.max * 1000.0, frame.onePercentLow * 1000.0, frame.fixedSteps, frame.droppedTime * 1000.0), "textMuted");
    if (history != shownHistory) {
        shownHistory = history;
        std::vector<float> milliseconds(history.size());
        std::ranges::transform(history, milliseconds.begin(), [](float seconds) { return seconds * 1000.0F; });
        gui.set("frames", {{"series", core::Json::array({{{"id", "frames"}, {"values", milliseconds}}})}});
    }

    const Stats::EventLoop& loop = stats.eventLoop;
    const std::string_view activity = loop.ran ? "work ran" : "nothing ran";
    if (!loop.pending) {
        showText(gui, "eventLoop", formatLine("Event loop budget {:.2f} ms, {}, nothing pending", loop.budget * 1000.0, activity));
    } else if (loop.idle == 0) {
        showText(gui, "eventLoop", formatLine("Event loop budget {:.2f} ms, {}, work left for the next frame", loop.budget * 1000.0, activity));
    } else if (loop.idle > 0) {
        showText(gui, "eventLoop", formatLine("Event loop budget {:.2f} ms, {}, next timer in {:.0f} ms", loop.budget * 1000.0, activity, loop.idle * 1000.0));
    } else {
        showText(gui, "eventLoop", formatLine("Event loop budget {:.2f} ms, {}, waiting for sockets and workers", loop.budget * 1000.0, activity));
    }

    const std::size_t stale = countStale(events) + countStale(signals);
    showText(gui, "stale", stale > 0 ? formatLine("{} events or signals keep listeners whose owner is gone.", stale) : std::string_view(), "warningText");
}

// Each scope sits under its parent by its depth.
void StatsWindow::updateProfiler() {
    for (const ProfileSample& sample : owner.getProfiler().getLastFrame()) {
        const std::span<std::string> cells = addRow(tables[kProfiler]);
        cells[0].append(static_cast<std::size_t>(sample.depth) * 2, ' ').append(sample.name);
        std::format_to(std::back_inserter(cells[1]), "{:.2f}", sample.seconds * 1000.0);
        std::format_to(std::back_inserter(cells[2]), "{}", sample.calls);
    }
}

// The scenes from the bottom of the stack up, each with the state it is in and the process mode it resolves to, and whether the scenes below it keep rendering.
void StatsWindow::updateScenes(ui::Gui& gui) {
    const core::SceneManager* scenes = owner.findService<core::SceneManager>();
    const std::size_t count = scenes != nullptr ? scenes->size() : 0;
    showText(gui, "noScenes", count == 0 ? std::string_view("No scene is on the stack.") : std::string_view());
    for (std::size_t index = 0; index < count; ++index) {
        const core::Scene& scene = scenes->at(index);
        const std::span<std::string> cells = addRow(tables[kScenes]);
        std::format_to(std::back_inserter(cells[0]), "{}. {}", index + 1, scene.getName());
        cells[1].assign(core::EnumNames<core::Scene::State>::name(scene.getState()));
        cells[2].assign(core::EnumNames<core::ProcessMode>::name(scenes->getProcessMode(index)));
        cells[3].assign(scene.isTransparent() ? "Yes" : "No");
    }
}

// A switch for every drawing the engine and the app know, by its place among them, which turns it on and off as the API does and follows the drawing when the API or a key turns it.
void StatsWindow::updateDrawings(ui::Gui& gui) {
    debug.readDrawingNames(drawingNames);
    if (drawingNames != shownDrawings) {
        core::Json toggles = core::Json::array();
        shownChecks.clear();
        for (std::size_t index = 0; index < drawingNames.size(); ++index) {
            const bool checked = debug.isDrawing(drawingNames[index]);
            toggles.push_back({{"kind", "haylen.toggle"}, {"id", formatId(kDrawingPrefix, index)}, {"text", drawingNames[index]}, {"checked", checked}});
            shownChecks.push_back(checked);
        }

        gui.replaceChildren("drawings", toggles);
        shownDrawings = drawingNames;
        return;
    }

    for (std::size_t index = 0; index < drawingNames.size(); ++index) {
        const bool checked = debug.isDrawing(drawingNames[index]);
        if (shownChecks[index] != checked) {
            shownChecks[index] = checked;
            gui.set(formatId(kDrawingPrefix, index), {{"checked", checked}});
        }
    }
}

// The counters come from the frame composer and every renderer, so the table lists whatever they reported, by their labels.
void StatsWindow::updateRendering() {
    for (const Counters::Counter& counter : stats.rendering.getCounters()) {
        const std::span<std::string> cells = addRow(tables[kRendering]);
        cells[0].assign(counter.label);
        std::format_to(std::back_inserter(cells[1]), "{}", counter.value);
    }
}

// A measure that the cache of its node answers costs nothing, so the share of hits tells how well the GUIs keep what they measured, and the roots tell why subtrees laid out again.
void StatsWindow::updateLayout(ui::Gui& gui) {
    const ui::LayoutStats& layout = stats.layout;
    showText(gui, "layoutWork", formatLine("Measures {}, answered by the cache {}, arranges {}", layout.measures, layout.cacheHits, layout.arranges));
    showText(gui, "layoutRoots", formatLine("Subtrees laid out again for a new area {}, for the theme, fonts or language {}, for changed nodes {}", layout.roots.area, layout.roots.environment, layout.roots.change));
}

void StatsWindow::updateResources(ui::Gui& gui) {
    const Stats::Memory& memory = stats.memory;
    showText(gui, "memory", formatLine("Scripts {}, textures {}, render targets {}, static batches {}, 3D meshes {}, render buffers {}, sounds {}, GPU memory held for later {}, copies of GPU content {}", formatBytes(0, static_cast<std::int64_t>(memory.scripts)), formatBytes(1, memory.textures), formatBytes(2, memory.targets), formatBytes(3, memory.batches), formatBytes(4, memory.meshes), formatBytes(5, memory.buffers), formatBytes(6, memory.sounds), formatBytes(7, static_cast<std::int64_t>(memory.gpuSpare)), formatBytes(8, memory.copies)));

    line.assign("Memory of plugins:");
    for (const core::MemoryClient::Category& category : memory.tracked) {
        std::format_to(std::back_inserter(line), " {} {}", core::Names::getText(category.name), formatBytes(0, category.bytes));
        std::format_to(std::back_inserter(line), " (peak {})", formatBytes(1, category.peak));
    }

    if (memory.tracked.empty()) {
        line.append(" none");
    }

    showText(gui, "trackedMemory", line);

    const Stats::Counts& counts = stats.counts;
    showText(gui, "counts", formatLine("Scenes {}, tweens {}, timers {}, voices {}, sockets {}", counts.scenes, counts.tweens, counts.timers, counts.voices, counts.sockets));
    showText(gui, "assets", formatLine("Assets cached {}, loading {}", counts.assetsCached, counts.assetsPending));

    line.assign("Voices by bus:");
    for (const Stats::Bus& bus : stats.buses) {
        std::format_to(std::back_inserter(line), " {} {}{}", bus.name, bus.voices, bus.processing ? "" : " (paused)");
    }

    showText(gui, "voices", line);
    showText(gui, "bodies", formatLine("Bodies 2D {}, contacts 2D {}, bodies 3D {}, particles 2D {}", counts.bodies2d, counts.contacts2d, counts.bodies3d, counts.particles2d));
}

// A pool that fills up makes the next GPU object fail, so its bar takes the tone of danger past nine tenths.
void StatsWindow::updatePools(ui::Gui& gui) {
    const std::vector<graphics::Device::Pool>& pools = stats.pools;
    const bool same = std::ranges::equal(pools, shownPools, [](const graphics::Device::Pool& pool, const std::string& name) { return pool.name == name; });
    if (!same) {
        core::Json bars = core::Json::array();
        shownPools.clear();
        forgetTexts(kPoolPrefix);
        for (std::size_t index = 0; index < pools.size(); ++index) {
            bars.push_back({{"kind", "haylen.progress"}, {"id", formatId(kPoolPrefix, index)}});
            shownPools.emplace_back(pools[index].name);
        }

        gui.replaceChildren("pools", bars);
        shownFractions.assign(pools.size(), -1.0F);
    }

    for (std::size_t index = 0; index < pools.size(); ++index) {
        const graphics::Device::Pool& pool = pools[index];
        const float fraction = pool.size > 0 ? static_cast<float>(pool.used) / static_cast<float>(pool.size) : 0.0F;
        showText(gui, formatId(kPoolPrefix, index), formatLine("Pool \"{}\" {} / {}", pool.name, pool.used, pool.size), {});
        if (shownFractions[index] != fraction) {
            shownFractions[index] = fraction;
            gui.set(formatId(kPoolPrefix, index), {{"value", fraction}, {"tone", fraction > 0.9F ? "danger" : "accent"}});
        }
    }
}

void StatsWindow::updateContent(ui::Gui& gui) {
    const content::ContentManager& content = owner.getContent();
    const content::ContentManager::Statistics statistics = content.getStatistics();
    showText(gui, "contentRelease", formatLine("Generation {}, {} files, {}", statistics.generation, statistics.catalogFiles, content.isProtected() ? "protected release" : "folder of the app"));
    showText(gui, "contentReads", formatLine("Shards open {}, reads running {}, chunks decoded {} ({} in {:.1f} ms)", statistics.openShards, statistics.activeReads, statistics.decodedChunks, formatBytes(0, static_cast<std::int64_t>(statistics.decodedBytes)), statistics.decodeTime * 1000.0));
    showText(gui, "contentShards", formatLine("Shards installed {}, from the store or the server {}, chunks missing {}, of them prefetched {}", statistics.installedShards, statistics.remoteShards, statistics.missingChunks, statistics.pendingPrefetch));
    showText(gui, "contentStore", formatLine("Store {} records ({})", statistics.storedRecords, formatBytes(0, static_cast<std::int64_t>(statistics.storedBytes))));
    showText(gui, "contentDownloads", formatLine("Downloaded {} in {} requests, {}/s, {} records waiting, {} transfers, {} resumed", formatBytes(0, static_cast<std::int64_t>(statistics.downloadedBytes)), statistics.requests, formatBytes(1, static_cast<std::int64_t>(statistics.downloadRate)), statistics.wantedRecords, statistics.activeTransfers, statistics.resumedRecords));
    showText(gui, "contentReuse", statistics.reusedBytes > 0 ? formatLine("The offered update reuses {} that the device holds", formatBytes(0, static_cast<std::int64_t>(statistics.reusedBytes))) : std::string_view());
}

void StatsWindow::updateObjects() {
    for (const ObjectCounter::Snapshot& object : stats.objects) {
        if (object.created == 0) {
            continue;
        }

        const std::span<std::string> cells = addRow(tables[kObjects]);
        cells[0].assign(object.name);
        std::format_to(std::back_inserter(cells[1]), "{}", object.alive);
        std::format_to(std::back_inserter(cells[2]), "{}", object.created);
        std::format_to(std::back_inserter(cells[3]), "{}", object.destroyed);
        if (object.bytes > 0) {
            cells[4].assign(formatBytes(0, object.bytes));
        }
    }
}

// A topic whose listeners outlived their owner carries a mark before its name.
void StatsWindow::updateTopics(ui::Gui& gui) {
    for (const auto& [index, topics] : {std::pair{kEvents, &events}, std::pair{kSignals, &signals}}) {
        for (const core::EventBus::Topic& topic : *topics) {
            const std::span<std::string> cells = addRow(tables[index]);
            cells[0].assign(topic.stale > 0 ? "! " : "").append(topic.name.empty() ? std::string_view("(Unnamed)") : std::string_view(topic.name));
            std::format_to(std::back_inserter(cells[1]), "{}", topic.listeners);
            std::format_to(std::back_inserter(cells[2]), "{}", topic.emissions);
            std::format_to(std::back_inserter(cells[3]), "{}", topic.stale);
        }
    }

    showVisible(gui, "events", !events.empty());
    showVisible(gui, "signals", !signals.empty());
}

// Each monitor has a chart of its history under a label with its value, and the charts follow the monitors that come and go.
void StatsWindow::updateMonitors(ui::Gui& gui) {
    const bool same = std::ranges::equal(monitors, shownMonitors, [](const std::shared_ptr<Monitor>& monitor, const std::string& name) { return monitor->getName() == name; });
    if (!same) {
        core::Json charts = core::Json::array();
        shownMonitors.clear();
        forgetTexts(kMonitorValuePrefix);
        for (std::size_t index = 0; index < monitors.size(); ++index) {
            charts.push_back({{"kind", "haylen.label"}, {"id", formatId(kMonitorValuePrefix, index)}, {"text", ""}});
            charts.push_back({{"kind", "haylen.chart"}, {"id", formatId("monitor", index)}, {"height", kMonitorHeight}, {"series", core::Json::array({{{"id", "values"}, {"values", core::Json::array()}}})}});
            shownMonitors.push_back(monitors[index]->getName());
        }

        gui.replaceChildren("monitors", charts);
        shownMonitorValues.assign(monitors.size(), {});
    }

    for (std::size_t index = 0; index < monitors.size(); ++index) {
        const Monitor& monitor = *monitors[index];
        showText(gui, formatId(kMonitorValuePrefix, index), formatLine("{} {:.3g}", monitor.getName(), monitor.getValue()));
        monitor.readHistory(monitorHistory);
        if (monitorHistory != shownMonitorValues[index]) {
            shownMonitorValues[index] = monitorHistory;
            gui.set(formatId("monitor", index), {{"series", core::Json::array({{{"id", "values"}, {"values", monitorHistory}}})}});
        }
    }
}

// The log builds its lines again only when they differ from the lines it shows.
void StatsWindow::updateLog(ui::Gui& gui) {
    if (std::ranges::equal(log, shownLog, [](const LogLine& entry, const LogLine& shown) { return entry.level == shown.level && entry.message == shown.message; })) {
        return;
    }

    core::Json lines = core::Json::array();
    for (const LogLine& entry : log) {
        lines.push_back({{"kind", "haylen.label"}, {"text", entry.message}, {"color", getLevelColor(entry.level)}});
    }

    gui.replaceChildren("log", lines);
    shownLog = log;
}

} // namespace haylen::debug
