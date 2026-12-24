#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/debug/LogLine.hpp"
#include "haylen/debug/Monitor.hpp"
#include "haylen/debug/Stats.hpp"
#include "haylen/debug/Window.hpp"
#include "haylen/ui/CollectionItems.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The statistics window of the debug tools, which shows while the statistics are in the mode `full`: frame times with their chart, the event loop, and sections that open and close for the profiler scopes, the scenes on the stack, the debug drawings with a switch for each, rendering, the layout of the UI, memory, the counts and the GPU pools, the reads and downloads of the content, object counts, signals and event listeners, the charts of the monitors and the recent log. Its texts, charts and rows change only when what they show changed, into storage the window keeps, so a frame that shows what the frame before it showed allocates nothing.
class StatsWindow final : public Window {
  public:
    static constexpr std::string_view kTitle = "Statistics";
    static constexpr std::string_view kDrawingsHint = "Each drawing that is on draws over every canvas of the app.";
    static constexpr std::string_view kDrawingPrefix = "drawing:";

    // The ids of the bars of the pools and of the labels of the monitors are these prefixes with the place of each one.
    static constexpr std::string_view kPoolPrefix = "pool";
    static constexpr std::string_view kMonitorValuePrefix = "monitorValue";
    static constexpr float kFrameChartMaximum = 50.0F;
    static constexpr float kTableHeight = 280.0F;
    static constexpr float kChartHeight = 120.0F;
    static constexpr float kMonitorHeight = 72.0F;

    // A section of the window that opens and closes, with the title of its header.
    struct Section {
        std::string_view id;
        std::string_view text;
    };

    // clang-format off
    static constexpr std::array<Section, 11> kSections{{
        {"profiler", "Profiler"}, {"scenes", "Scenes"}, {"drawings", "Drawings"}, {"rendering", "Rendering"}, {"layout", "Layout"}, {"resources", "Memory, counters and GPU pools"},
        {"content", "Content"}, {"objects", "Objects"}, {"topics", "Signals and events"}, {"monitors", "Monitors"}, {"log", "Log"},
    }};
    // clang-format on

    StatsWindow(core::Engine& engine, DebugPlugin& plugin) noexcept : owner(engine), debug(plugin) {}

    [[nodiscard]] std::string_view getTitle() const override {
        return kTitle;
    }
    [[nodiscard]] bool isShown() const override;
    [[nodiscard]] core::Json buildBody() override;
    void update(ui::Gui& gui, double seconds) override;
    void hear(ui::Gui& gui, const ui::NodeEvent& event) override;
    void close() override;

  private:
    // A table of the window: the cells of its rows in this update, column by column, the cells it shows and the source of its rows, which takes new rows only when a cell changed.
    struct Table {
        std::string_view id;
        std::size_t columns = 0;
        std::vector<std::string> cells;
        std::size_t used = 0;
        std::vector<std::string> shown;
        std::shared_ptr<ui::CollectionItems> rows;
    };

    // What a label or a progress bar shows.
    struct Shown {
        std::string text;
        std::string color;
    };

    static constexpr std::size_t kProfiler = 0;
    static constexpr std::size_t kScenes = 1;
    static constexpr std::size_t kRendering = 2;
    static constexpr std::size_t kObjects = 3;
    static constexpr std::size_t kEvents = 4;
    static constexpr std::size_t kSignals = 5;

    [[nodiscard]] static std::string_view getLevelColor(core::Log::Level level) noexcept;
    [[nodiscard]] static std::size_t countStale(const std::vector<core::EventBus::Topic>& topics) noexcept;
    [[nodiscard]] static core::Json makeGrid(std::string_view id, float height, std::initializer_list<std::string_view> columns);

    // Writes a count of bytes, such as `1.5 MB`, into the text of a slot, which keeps its storage, and returns it.
    [[nodiscard]] const std::string& formatBytes(std::size_t slot, std::int64_t bytes);

    // Writes the text into the line, which keeps its storage, and returns it.
    template <typename... Arguments> std::string_view formatLine(std::format_string<Arguments...> format, Arguments&&... arguments) {
        line.clear();
        std::format_to(std::back_inserter(line), format, std::forward<Arguments>(arguments)...);
        return line;
    }

    // Writes the id of the node of a place in a list, such as `pool2`, into the id buffer, and returns it.
    std::string_view formatId(std::string_view prefix, std::size_t index);

    // Sets the text of a node, and the color of a label when one is given, only when they differ from what the node shows, and hides a node without text.
    void showText(ui::Gui& gui, std::string_view id, std::string_view text, std::string_view color = "text");
    void showVisible(ui::Gui& gui, std::string_view id, bool visible);

    // Forgets what the nodes whose ids start with the prefix show, since the list that holds them builds them again.
    void forgetTexts(std::string_view prefix);

    // Starts a row of a table and returns the storage of its cells, emptied.
    std::span<std::string> addRow(Table& table);

    // Hands a table its rows when a cell differs from those it shows, and starts the next update.
    static void showRows(Table& table);
    void connect(ui::Gui& gui);

    void updateFrame(ui::Gui& gui);
    void updateProfiler();
    void updateScenes(ui::Gui& gui);
    void updateDrawings(ui::Gui& gui);
    void updateRendering();
    void updateLayout(ui::Gui& gui);
    void updateResources(ui::Gui& gui);
    void updatePools(ui::Gui& gui);
    void updateContent(ui::Gui& gui);
    void updateObjects();
    void updateTopics(ui::Gui& gui);
    void updateMonitors(ui::Gui& gui);
    void updateLog(ui::Gui& gui);

    core::Engine& owner;
    DebugPlugin& debug;
    Stats stats;
    std::vector<float> history;
    std::vector<float> monitorHistory;
    std::vector<std::shared_ptr<Monitor>> monitors;
    std::vector<LogLine> log;
    std::vector<core::EventBus::Topic> events;
    std::vector<core::EventBus::Topic> signals;
    std::vector<std::string> drawingNames;
    std::string line;
    std::string idBuffer;
    std::array<std::string, 9> bytes;

    // What the GUI shows, which an update compares with what it would show.
    std::map<std::string, Shown, std::less<>> texts;
    std::map<std::string, bool, std::less<>> visibility;
    std::vector<float> shownHistory;
    std::vector<std::string> shownDrawings;
    std::vector<bool> shownChecks;
    std::vector<std::string> shownPools;
    std::vector<float> shownFractions;
    std::vector<std::string> shownMonitors;
    std::vector<std::vector<float>> shownMonitorValues;
    std::vector<LogLine> shownLog;

    std::array<Table, 6> tables{{{"profiler", 3, {}, 0, {}, {}}, {"scenes", 4, {}, 0, {}, {}}, {"rendering", 2, {}, 0, {}, {}}, {"objects", 5, {}, 0, {}, {}}, {"events", 4, {}, 0, {}, {}}, {"signals", 4, {}, 0, {}, {}}}};
    const ui::Gui* connected = nullptr;
};

} // namespace haylen::debug
