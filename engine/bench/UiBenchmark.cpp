#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <new>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/core/Application.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/platform/NativeViewsProvider.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Opens and scrolls a settings screen, flings collections of a hundred thousand items of three types, in a list, in a grid and in a list whose rows show native views, scrolls a table and a tree of twenty and of ten thousand rows, and opens, scrolls and types in an editor, on the headless platform, through its null device or offscreen through the device that `--graphics-api` names, and prints the CPU time of a frame, the time to the first complete frame, the GPU time, how many items the cells bound and how many cells each phase created. It ends with the heap bytes that a plain node and a resolved style take.
class UiBenchmark final {
  public:
    // Follows the blocks that the frame thread allocates while it measures, which the replaced global allocation functions report, so what a measurement frees again never counts.
    class HeapMeter final {
      public:
        static void start() {
            blocks.clear();
            measuring = true;
        }

        // Returns the bytes of the blocks that the measurement allocated and still holds.
        [[nodiscard]] static std::size_t stop() {
            measuring = false;
            std::size_t bytes = 0;
            for (const auto& [address, size] : blocks) {
                bytes += size;
            }

            blocks.clear();
            return bytes;
        }

        // The map of the blocks allocates too, which the meter leaves out.
        static void record(void* memory, std::size_t size) {
            if (measuring && memory != nullptr) {
                measuring = false;
                blocks.insert_or_assign(memory, size);
                measuring = true;
            }
        }

        static void forget(void* memory) noexcept {
            if (measuring && memory != nullptr) {
                measuring = false;
                blocks.erase(memory);
                measuring = true;
            }
        }

      private:
        static thread_local bool measuring;
        static std::unordered_map<void*, std::size_t> blocks;
    };

    static int run(BenchmarkGpu& gpu) {
        CountingNativeViews nativeViews;
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-ui-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        for (const auto& [path, text] : {std::pair<std::string, std::string_view>{"haylen.json", R"({"name": "UI Benchmark", "identifier": "com.haylen.app.uibenchmark"})"}, {"source/main.lua", ""}}) {
            files.emplace(path, std::vector<std::uint8_t>(text.begin(), text.end()));
        }

        const auto package = std::make_shared<io::MemoryPackage>("ui-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [&nativeViews] { return std::make_unique<Application>(nativeViews); });

        gpu.printDevice(engine);
        measureSettings(engine, gpu);
        BenchmarkTable::printTitles("Layout and phase", kColumns);
        measure(engine, gpu, "list", kList, [](std::size_t index) { return index % 50 == 0 ? "header" : index % 3 == 0 ? "detail" : "plain"; }, "detail");
        measure(engine, gpu, "grid", kGrid, [](std::size_t index) { return index % 40 == 0 ? "header" : index % 7 == 0 ? "wide" : "tile"; }, "tile");
        measure(engine, gpu, "native views", kNativeList, [](std::size_t) { return "view"; }, "view");
        BenchmarkTable::printValue("  Native views made", std::to_string(nativeViews.made));
        BenchmarkTable::printValue("  Frames of native views that the platform placed", std::to_string(nativeViews.placed));
        measureRows(engine, gpu);
        measureCharts(engine, gpu);
        measureEditor(engine, gpu);
        measureFolds(engine, gpu);
        measureChanges(engine, gpu);
        measureMemory(engine);
        const bool failed = engine.getError() != nullptr;
        engine.stop();
        return failed ? 1 : 0;
    }

  private:
    // Counts the items its cells bind by the one field every type binds.
    class CountingItems final : public ui::CollectionItems {
      public:
        void readValue(std::size_t index, std::string_view field, core::Json& value) const override {
            binds += field == "title" ? 1U : 0U;
            ui::CollectionItems::readValue(index, field, value);
        }

        mutable std::uint64_t binds = 0;
    };

    // Stands for a platform that shows every native view above the GUI, and counts the views that it made and the frames that it placed, so the time of a frame is that of the engine alone.
    class CountingNativeViews final : public platform::NativeViewsProvider {
      public:
        [[nodiscard]] platform::NativeViewsClient::Stacking getStacking() noexcept override {
            return platform::NativeViewsClient::Stacking::Above;
        }

        [[nodiscard]] platform::NativeOverlayClient openOverlay(std::uint32_t) override {
            throw std::logic_error("The native views of the benchmark lie above the GUI, which needs no overlay.");
        }

        [[nodiscard]] platform::NativeViewClient create(HaylenCallback events, const platform::NativeViewsClient::Options&) override {
            const View& view = *views.emplace_back(std::make_unique<View>(*this, core::ContractCallback(events)));
            ++made;
            view.reportReady();
            return views.back()->getClient();
        }

        std::uint64_t made = 0;
        std::uint64_t placed = 0;

      private:
        class View final : public platform::NativeViewProvider {
          public:
            View(CountingNativeViews& counts, core::ContractCallback events) : owner(counts), callback(std::move(events)) {}

            void update(const platform::NativeViewClient::Frame&) override {
                ++owner.placed;
            }
            void release() noexcept override {
                callback.release();
            }

            void reportReady() const {
                const HaylenPlatformNativeViewsEvent event = platform::NativeViewsClient::Event::toC({.kind = platform::NativeViewsClient::EventKind::Ready});
                callback.invoke(event.header);
            }

          private:
            CountingNativeViews& owner;
            core::ContractCallback callback;
        };

        std::vector<std::unique_ptr<View>> views;
    };

    // Provides the native views to the UI, which the headless platform shows none of.
    class NativeViewsPlugin final : public core::Plugin {
      public:
        explicit NativeViewsPlugin(CountingNativeViews& provided) : views(provided) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("benchmark-native-views");
            definition.setName("Native Views of the Benchmark");
            definition.provide(platform::NativeViewsClient::kName, views.getObject());
        }

      private:
        CountingNativeViews& views;
    };

    // The Lua application of the package with the plugin of the native views.
    class Application final : public core::Application {
      public:
        explicit Application(CountingNativeViews& provided) : views(provided) {}

        void configurePlugins(core::PluginSet& set) override {
            application.configurePlugins(set);
            set.add(std::make_unique<NativeViewsPlugin>(views));
        }
        void configure(core::AppConfig& config) override {
            application.configure(config);
        }
        void start(core::Engine& engine) override {
            application.start(engine);
        }
        void stop(core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        CountingNativeViews& views;
        lua::Application application;
    };

    static constexpr std::size_t kItems = 100000;
    static constexpr std::array<std::string_view, 5> kColumns{"GPU ms", "Binds", "Binder calls", "Cells made", "Cells alive"};
    static constexpr int kFlingFrames = 900;
    static constexpr int kRestFrames = 300;
    static constexpr int kFlingEvery = 45;
    static constexpr int kDragFrames = 5;
    static constexpr int kWarmupFrames = 30;
    static constexpr int kSettleFrames = 300;
    static constexpr float kFrameSeconds = 1.0F / 60.0F;
    static constexpr std::size_t kEditorLines = 100000;
    static constexpr std::size_t kFoldedLines = 50000;
    static constexpr std::size_t kBlockLines = 5;
    static constexpr int kOpenRuns = 10;
    static constexpr std::size_t kGroupNodes = 10;
    static constexpr int kChangeRuns = 300;
    static constexpr int kTypeFrames = 300;
    static constexpr int kSettingsSections = 8;
    static constexpr std::size_t kNodes = 1000;
    static constexpr std::size_t kCharts = 12;
    static constexpr std::chrono::seconds kCompleteWait{10};

    static constexpr const char* kList = R"({"kind": "collection", "id": "items", "grow": 1, "padding": 24, "types": {
        "header": {"template": {"kind": "sectionTitle", "part": "title", "bind": {"text": "title"}}, "sticky": true},
        "plain": {"template": {"kind": "row", "gap": 16, "children": [{"kind": "label", "part": "index", "bind": {"text": "$index"}, "width": 160}, {"kind": "label", "part": "title", "bind": {"text": "title"}, "grow": 1}]}},
        "detail": {"template": {"kind": "card", "children": [{"kind": "label", "part": "title", "bind": {"text": "title"}}, {"kind": "label", "part": "caption", "font": "caption", "color": "textMuted", "text": ""}]}}
    }})";

    static constexpr const char* kGrid = R"({"kind": "collection", "id": "items", "grow": 1, "padding": 24, "layout": "grid", "minCellSize": 300, "cellAspect": 0.75, "types": {
        "header": {"template": {"kind": "sectionTitle", "part": "title", "bind": {"text": "title"}}, "span": "full", "sticky": true},
        "tile": {"template": {"kind": "card", "children": [{"kind": "label", "part": "title", "bind": {"text": "title"}}, {"kind": "label", "part": "caption", "font": "caption", "text": ""}]}},
        "wide": {"template": {"kind": "card", "children": [{"kind": "label", "part": "title", "bind": {"text": "title"}, "font": "heading"}]}, "span": 2}
    }})";

    static constexpr const char* kNativeList = R"({"kind": "collection", "id": "items", "grow": 1, "padding": 24, "types": {
        "view": {"template": {"kind": "card", "children": [{"kind": "label", "part": "title", "bind": {"text": "title"}}, {"kind": "label", "part": "caption", "font": "caption", "text": ""}, {"kind": "nativeView", "plugin": "benchmark", "view": "card", "height": 240}]}}
    }})";

    // A settings screen as apps have them: sections of rows with a toggle, a slider, a combo box, a stepper and a segmented control, inside an area that scrolls.
    [[nodiscard]] static core::Json makeSettings() {
        const core::Json items = core::Json::parse(R"([{"id": "low", "text": "Low"}, {"id": "medium", "text": "Medium"}, {"id": "high", "text": "High"}])");
        core::Json rows = core::Json::array();
        for (int section = 1; section <= kSettingsSections; ++section) {
            const std::array<core::Json, 5> controls{{
                {{"kind", "toggle"}, {"checked", section % 2 == 0}},
                {{"kind", "slider"}, {"value", 0.1 * section}},
                {{"kind", "combo"}, {"items", items}, {"selected", "medium"}},
                {{"kind", "stepper"}, {"value", section}},
                {{"kind", "segmentedControl"}, {"items", items}, {"selected", "high"}},
            }};
            rows.push_back({{"kind", "sectionTitle"}, {"text", std::format("Section {}", section)}});
            for (const core::Json& control : controls) {
                rows.push_back({{"kind", "settingsRow"}, {"label", std::format("Setting {}", rows.size())}, {"caption", "What the setting changes in the app"}, {"children", core::Json::array({control})}});
            }
        }

        const core::Json form{{"kind", "settingsForm"}, {"children", std::move(rows)}};
        return {{"kind", "scroll"}, {"id", "settings"}, {"grow", 1}, {"children", core::Json::array({form})}};
    }

    // Opens the screen until a frame shows it complete, as the splash screen waits for the first complete frame of an app, once with the caches of the engine empty and then warm, and scrolls it.
    static void measureSettings(core::Engine& engine, BenchmarkGpu& gpu) {
        const core::Json definition{{"kind", "column"}, {"children", core::Json::array({makeSettings()})}};
        auto& plugin = engine.getService<ui::Ui>();
        BenchmarkTable::printTitles("Settings screen", std::array{kColumns[0]});

        gpu.resetFrames();
        plugin.unmount(*open(engine, gpu, definition));
        BenchmarkTable::addRow("settings, first complete frame, cold", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        engine.frame(kFrameSeconds);

        gpu.resetFrames();
        for (int run = 0; run < kOpenRuns; ++run) {
            plugin.unmount(*open(engine, gpu, definition));
            engine.frame(kFrameSeconds);
        }

        BenchmarkTable::addRow("settings, first complete frame, warm", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        const std::shared_ptr<ui::Gui> gui = open(engine, gpu, definition);
        for (int frame = 0; frame < kWarmupFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        const ui::Component* shown = gui->find("settings");
        const math::Rect2D area = shown != nullptr ? shown->getBounds() : math::Rect2D{};
        gpu.resetFrames();

        // The screen is only a few views long, so every other fling brings it back, and the frames scroll instead of pushing against its end.
        for (int frame = 0; frame < kFlingFrames; ++frame) {
            fling(engine, area, frame % kFlingEvery, frame / kFlingEvery % 2 == 1);
            timeFrame(engine, gpu);
        }

        BenchmarkTable::addRow("settings, scroll", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        for (int frame = 0; frame < kSettleFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        gpu.resetFrames();
        for (int frame = 0; frame < kRestFrames; ++frame) {
            timeFrame(engine, gpu);
        }

        BenchmarkTable::addRow("settings, rest", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        plugin.unmount(*gui);
        engine.frame(kFrameSeconds);
    }

    // Makes and mounts the GUI and adds the time until the frame that shows it complete.
    [[nodiscard]] static std::shared_ptr<ui::Gui> open(core::Engine& engine, BenchmarkGpu& gpu, const core::Json& definition) {
        auto& plugin = engine.getService<ui::Ui>();
        const auto started = std::chrono::steady_clock::now();
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(definition, ui::Placement::Screen);
        plugin.mount(gui);
        do {
            engine.frame(kFrameSeconds);
            if (std::chrono::steady_clock::now() - started > kCompleteWait) {
                throw std::runtime_error("The settings screen of the benchmark drew no complete frame within ten seconds.");
            }
        } while (!engine.isFrameComplete());

        gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
        return gui;
    }

    // The bytes of a plain node are what a GUI of a thousand empty columns takes over one without them, as it was made and once it drew, and the bytes of a resolved style those of a copy of the style of such a node with its storage.
    static void measureMemory(core::Engine& engine) {
        BenchmarkTable::printValue("Plain node, made, heap bytes", std::to_string((measureGui(engine, kNodes, false) - measureGui(engine, 0, false)) / kNodes));
        static_cast<void>(measureGui(engine, kNodes, true));
        BenchmarkTable::printValue("Plain node, drawn, heap bytes", std::to_string((measureGui(engine, kNodes, true) - measureGui(engine, 0, true)) / kNodes));

        auto& plugin = engine.getService<ui::Ui>();
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(makeColumns(1), ui::Placement::Screen);
        plugin.mount(gui);
        engine.frame(kFrameSeconds);
        const ui::Component* node = gui->find("node");
        if (node == nullptr) {
            throw std::runtime_error("The benchmark found no plain node to measure the style of.");
        }

        HeapMeter::start();
        const auto style = std::make_unique<ui::ResolvedStyle>(node->getStyle());
        const std::size_t bytes = HeapMeter::stop();
        BenchmarkTable::printValue("Resolved style of a plain node, heap bytes", std::to_string(bytes));
        plugin.unmount(*gui);
        engine.frame(kFrameSeconds);
    }

    [[nodiscard]] static core::Json makeColumns(std::size_t count) {
        core::Json nodes = core::Json::array();
        for (std::size_t index = 0; index < count; ++index) {
            nodes.push_back(index == 0 ? core::Json{{"kind", "column"}, {"id", "node"}} : core::Json{{"kind", "column"}});
        }

        return {{"kind", "column"}, {"children", std::move(nodes)}};
    }

    // The heap bytes that a GUI of the count of empty columns holds, once it was made or once it drew.
    [[nodiscard]] static std::size_t measureGui(core::Engine& engine, std::size_t count, bool drawn) {
        const core::Json definition = makeColumns(count);
        auto& plugin = engine.getService<ui::Ui>();
        HeapMeter::start();
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(definition, ui::Placement::Screen);
        if (drawn) {
            plugin.mount(gui);
            engine.frame(kFrameSeconds);
            engine.frame(kFrameSeconds);
        }

        const std::size_t bytes = HeapMeter::stop();
        if (drawn) {
            plugin.unmount(*gui);
            engine.frame(kFrameSeconds);
        }

        return bytes;
    }

    template <typename TypeOf> static void measure(core::Engine& engine, BenchmarkGpu& gpu, const char* name, const char* definition, TypeOf typeOf, std::string_view boundType) {
        auto& plugin = engine.getService<ui::Ui>();
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(core::Json::parse(std::string(R"({"kind": "column", "children": [)") + definition + "]}"), ui::Placement::Screen);
        plugin.mount(gui);
        ui::Collection& collection = gui->getCollection("items");

        std::vector<ui::CollectionItems::Item> items(kItems);
        for (std::size_t index = 0; index < kItems; ++index) {
            items[index] = {.id = "item-" + std::to_string(index), .type = typeOf(index), .fields = {{"title", "Item " + std::to_string(index + 1)}, {"caption", "Seed " + std::to_string(index * 2654435761U % 100000)}}};
        }

        auto source = std::make_shared<CountingItems>();
        source->assign(std::move(items));
        std::uint64_t binderCalls = 0;
        // clang-format off
        collection.setBinder(boundType, [&binderCalls, &source](ui::CollectionCell& cell, std::size_t index) {
            ++binderCalls;
            core::Json caption;
            source->readValue(index, "caption", caption);
            cell.set("caption", {{"text", std::move(caption)}});
        });
        // clang-format on
        collection.setSource(source);

        for (int frame = 0; frame < kWarmupFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        const math::Rect2D area = collection.getBounds();
        // clang-format off
        report(engine, gpu, name, "fling", kFlingFrames, *source, binderCalls, [&engine, &area](int frame) {
            fling(engine, area, frame % kFlingEvery);
        });
        // clang-format on
        for (int frame = 0; frame < kSettleFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        report(engine, gpu, name, "rest", kRestFrames, *source, binderCalls, [](int) {});
        plugin.unmount(*gui);
        engine.frame(kFrameSeconds);
    }

    // Flings a table and a tree inside a scroll and lets them rest, with the few rows that a view shows and with many more, which should cost the same.
    static void measureRows(core::Engine& engine, BenchmarkGpu& gpu) {
        auto& plugin = engine.getService<ui::Ui>();
        BenchmarkTable::printTitles("Tables and trees", std::array{kColumns[0]});
        for (const char* kind : {"table", "tree"}) {
            for (const std::size_t count : {std::size_t{20}, std::size_t{10000}}) {
                const std::shared_ptr<ui::Gui> gui = open(engine, gpu, makeRows(kind, count));
                for (int frame = 0; frame < kWarmupFrames; ++frame) {
                    engine.frame(kFrameSeconds);
                }

                const ui::Component* shown = gui->find("view");
                const math::Rect2D area = shown != nullptr ? shown->getBounds() : math::Rect2D{};
                gpu.resetFrames();
                for (int frame = 0; frame < kFlingFrames; ++frame) {
                    fling(engine, area, frame % kFlingEvery, frame / kFlingEvery % 2 == 1);
                    timeFrame(engine, gpu);
                }

                BenchmarkTable::addRow(std::format("{} of {} rows, scroll", kind, count), gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
                for (int frame = 0; frame < kSettleFrames; ++frame) {
                    engine.frame(kFrameSeconds);
                }

                gpu.resetFrames();
                for (int frame = 0; frame < kRestFrames; ++frame) {
                    timeFrame(engine, gpu);
                }

                BenchmarkTable::addRow(std::format("{} of {} rows, rest", kind, count), gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
                plugin.unmount(*gui);
                engine.frame(kFrameSeconds);
            }
        }
    }

    // Shows a dashboard of charts at rest, with few values and with many, which draws from what the charts painted once.
    static void measureCharts(core::Engine& engine, BenchmarkGpu& gpu) {
        auto& plugin = engine.getService<ui::Ui>();
        BenchmarkTable::printTitles("Charts", std::array{kColumns[0]});
        for (const std::size_t count : {std::size_t{0}, std::size_t{20}, std::size_t{1000}}) {
            const std::shared_ptr<ui::Gui> gui = open(engine, gpu, makeCharts(count));
            for (int frame = 0; frame < kWarmupFrames; ++frame) {
                engine.frame(kFrameSeconds);
            }

            gpu.resetFrames();
            for (int frame = 0; frame < kRestFrames; ++frame) {
                timeFrame(engine, gpu);
            }

            BenchmarkTable::addRow(std::format("{} charts of {} values, rest", kCharts, count), gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
            plugin.unmount(*gui);
            engine.frame(kFrameSeconds);
        }
    }

    // Areas whose values cross zero, four in each row.
    [[nodiscard]] static core::Json makeCharts(std::size_t count) {
        core::Json rows = core::Json::array();
        for (std::size_t first = 0; first < kCharts; first += 4) {
            core::Json charts = core::Json::array();
            for (std::size_t index = first; index < first + 4; ++index) {
                core::Json values = core::Json::array();
                for (std::size_t at = 0; at < count; ++at) {
                    values.push_back(static_cast<int>((at * 37 + index * 11) % 41) - 12);
                }

                charts.push_back({{"kind", "chart"}, {"grow", 1}, {"height", 200}, {"series", core::Json::array({core::Json{{"id", "profit"}, {"type", "area"}, {"values", std::move(values)}}})}});
            }

            rows.push_back({{"kind", "row"}, {"children", std::move(charts)}});
        }

        return {{"kind", "column"}, {"id", "view"}, {"children", std::move(rows)}};
    }

    [[nodiscard]] static core::Json makeRows(std::string_view kind, std::size_t count) {
        core::Json rows = core::Json::array();
        for (std::size_t index = 0; index < count; ++index) {
            const std::string id = std::format("row{}", index);
            rows.push_back(kind == "table" ? core::Json{{"id", id}, {"cells", {std::format("Player {}", index), index * 7 % 1000, "Harbor"}}} : core::Json{{"id", id}, {"text", std::format("Folder {}", index)}});
        }

        core::Json node{{"kind", kind}, {"id", "rows"}, {kind == "table" ? "rows" : "items", std::move(rows)}};
        if (kind == "table") {
            node["columns"] = core::Json::array({{{"text", "Name"}}, {{"text", "Score"}, {"width", 120}}, {{"text", "Place"}}});
        }

        const core::Json view{{"kind", "scroll"}, {"id", "view"}, {"grow", 1}, {"children", core::Json::array({node})}};
        return {{"kind", "column"}, {"children", core::Json::array({view})}};
    }

    // Opens the editor again for every run, flings its lines as a finger does and types a character in every frame, timing the frame of each step.
    static void measureEditor(core::Engine& engine, BenchmarkGpu& gpu) {
        std::string source;
        for (std::size_t index = 1; index <= kEditorLines; ++index) {
            source += std::format("local tide{} = harbor:skiff({}, {}) -- Line {}\n", index, index % 60, index % 24, index);
        }

        const core::Json editor{{"kind", "textEditor"}, {"id", "editor"}, {"grow", 1}, {"lineNumbers", true}, {"wrap", false}, {"font", "monospace"}, {"value", std::move(source)}};
        const core::Json definition{{"kind", "column"}, {"children", core::Json::array({editor})}};
        auto& plugin = engine.getService<ui::Ui>();
        BenchmarkTable::printTitles("Editor of 100000 lines", std::array{kColumns[0]});

        gpu.resetFrames();
        for (int run = 0; run < kOpenRuns; ++run) {
            const auto started = std::chrono::steady_clock::now();
            const std::shared_ptr<ui::Gui> opened = plugin.createGui(definition, ui::Placement::Screen);
            plugin.mount(opened);
            engine.frame(kFrameSeconds);
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
            plugin.unmount(*opened);
            engine.frame(kFrameSeconds);
        }

        BenchmarkTable::addRow("editor, open", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        const std::shared_ptr<ui::Gui> gui = plugin.createGui(definition, ui::Placement::Screen);
        plugin.mount(gui);
        for (int frame = 0; frame < kWarmupFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        const ui::Component* shown = gui->find("editor");
        const math::Rect2D area = shown != nullptr ? shown->getBounds() : math::Rect2D{};
        gpu.resetFrames();
        for (int frame = 0; frame < kFlingFrames; ++frame) {
            fling(engine, area, frame % kFlingEvery);
            timeFrame(engine, gpu);
        }

        BenchmarkTable::addRow("editor, scroll", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        gui->command(plugin.getContext(), "editor", "focus", core::Json::object());
        engine.frame(kFrameSeconds);
        gpu.resetFrames();
        for (int frame = 0; frame < kTypeFrames; ++frame) {
            platform::Event typed;
            typed.type = platform::Event::Type::Character;
            typed.character = frame % 40 == 39 ? U'\n' : static_cast<char32_t>(U'a' + static_cast<char32_t>(frame % 26));
            engine.handleEvent(typed);
            timeFrame(engine, gpu);
        }

        BenchmarkTable::addRow("editor, type", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        plugin.unmount(*gui);
        engine.frame(kFrameSeconds);
    }

    // Flings a code editor of functions and lets it rest, with every line open and with every function folded, which should cost the same.
    static void measureFolds(core::Engine& engine, BenchmarkGpu& gpu) {
        std::string source;
        for (std::size_t index = 0; index < kFoldedLines; ++index) {
            const std::size_t line = index % kBlockLines;
            if (line == 0) {
                source += std::format("function tide{}()\n", index);
            } else if (line == kBlockLines - 1) {
                source += "end\n";
            } else {
                source += std::format("    harbor:skiff({}, {})\n", index, line);
            }
        }

        const core::Json editor{{"kind", "codeEditor"}, {"id", "editor"}, {"grow", 1}, {"value", std::move(source)}};
        auto& plugin = engine.getService<ui::Ui>();
        const std::shared_ptr<ui::Gui> gui = plugin.createGui({{"kind", "column"}, {"children", core::Json::array({editor})}}, ui::Placement::Screen);
        plugin.mount(gui);
        for (int frame = 0; frame < kSettleFrames; ++frame) {
            engine.frame(kFrameSeconds);
        }

        const ui::Component* shown = gui->find("editor");
        const math::Rect2D area = shown != nullptr ? shown->getBounds() : math::Rect2D{};
        BenchmarkTable::printTitles("Code editor of 50000 lines", std::array{kColumns[0]});
        for (const bool folded : {false, true}) {
            const char* state = folded ? "folded" : "open";
            if (folded) {
                gpu.resetFrames();
                gui->command(plugin.getContext(), "editor", "foldAll", core::Json::object());
                timeFrame(engine, gpu);
                BenchmarkTable::addRow("editor, first folded frame", gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
            }

            gpu.resetFrames();
            for (int frame = 0; frame < kFlingFrames; ++frame) {
                fling(engine, area, frame % kFlingEvery, frame / kFlingEvery % 2 == 1);
                timeFrame(engine, gpu);
            }

            BenchmarkTable::addRow(std::format("editor {}, scroll", state), gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
            for (int frame = 0; frame < kSettleFrames; ++frame) {
                engine.frame(kFrameSeconds);
            }

            gpu.resetFrames();
            for (int frame = 0; frame < kRestFrames; ++frame) {
                timeFrame(engine, gpu);
            }

            BenchmarkTable::addRow(std::format("editor {}, rest", state), gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
        }

        plugin.unmount(*gui);
        engine.frame(kFrameSeconds);
    }

    // Replaces the one child of a small node on a screen of few nodes and on one of many, which should cost the same: the call by itself, the frame that shows the new child and a frame at rest.
    static void measureChanges(core::Engine& engine, BenchmarkGpu& gpu) {
        auto& plugin = engine.getService<ui::Ui>();
        BenchmarkTable::printTitles("One child replaced", std::array{kColumns[0]});
        for (const std::size_t count : {std::size_t{50}, std::size_t{5000}}) {
            const std::shared_ptr<ui::Gui> gui = plugin.createGui(makeGroups(count), ui::Placement::Screen);
            plugin.mount(gui);
            for (int frame = 0; frame < kSettleFrames; ++frame) {
                engine.frame(kFrameSeconds);
            }

            std::array<std::vector<double>, 2> times;
            for (int run = 0; run < kChangeRuns; ++run) {
                const core::Json children = core::Json::array({core::Json{{"kind", "label"}, {"id", std::format("message{}", run)}, {"text", std::format("Message {}", run)}}});
                const auto started = std::chrono::steady_clock::now();
                gui->replaceChildren("slot", children);
                const auto replaced = std::chrono::steady_clock::now();
                engine.frame(kFrameSeconds);
                times[0].push_back(std::chrono::duration<double, std::milli>(replaced - started).count());
                times[1].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - replaced).count());
            }

            BenchmarkTable::addRow(std::format("screen of {} nodes, call", count), times[0], std::array{gpu.getGpuColumn()});
            BenchmarkTable::addRow(std::format("screen of {} nodes, frame after", count), times[1], std::array{gpu.getGpuColumn()});
            gpu.resetFrames();
            for (int frame = 0; frame < kRestFrames; ++frame) {
                timeFrame(engine, gpu);
            }

            BenchmarkTable::addRow(std::format("screen of {} nodes, rest", count), gpu.getFrameTimes(), std::array{gpu.getGpuColumn()});
            plugin.unmount(*gui);
            engine.frame(kFrameSeconds);
        }
    }

    // A scroll of groups of labels with ids, below the small node whose child changes.
    [[nodiscard]] static core::Json makeGroups(std::size_t count) {
        core::Json groups = core::Json::array();
        for (std::size_t first = 0; first < count; first += kGroupNodes) {
            core::Json labels = core::Json::array();
            for (std::size_t index = first + 1; index < first + kGroupNodes; ++index) {
                labels.push_back({{"kind", "label"}, {"id", std::format("label{}", index)}, {"text", std::format("Player {}", index)}});
            }

            groups.push_back({{"kind", "column"}, {"id", std::format("group{}", first)}, {"children", std::move(labels)}});
        }

        const core::Json slot{{"kind", "column"}, {"id", "slot"}, {"children", core::Json::array({core::Json{{"kind", "label"}, {"text", "Message"}}})}};
        const core::Json view{{"kind", "scroll"}, {"grow", 1}, {"children", core::Json::array({core::Json{{"kind", "column"}, {"children", std::move(groups)}}})}};
        return {{"kind", "column"}, {"children", core::Json::array({slot, view})}};
    }

    static void timeFrame(core::Engine& engine, BenchmarkGpu& gpu) {
        const auto started = std::chrono::steady_clock::now();
        engine.frame(kFrameSeconds);
        gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started).count());
    }

    template <typename Step> static void report(core::Engine& engine, BenchmarkGpu& gpu, const char* name, const char* phase, int count, const CountingItems& source, const std::uint64_t& binderCalls, Step step) {
        const debug::ObjectCounter::Snapshot cellsBefore = *debug::ObjectCounter::find("UiCell");
        const std::uint64_t bindsBefore = source.binds;
        const std::uint64_t callsBefore = binderCalls;
        gpu.resetFrames();

        for (int frame = 0; frame < count; ++frame) {
            step(frame);
            timeFrame(engine, gpu);
        }

        const debug::ObjectCounter::Snapshot cells = *debug::ObjectCounter::find("UiCell");
        const std::array<BenchmarkTable::Column, 5> columns{{
            gpu.getGpuColumn(),
            {kColumns[1], std::to_string(source.binds - bindsBefore)},
            {kColumns[2], std::to_string(binderCalls - callsBefore)},
            {kColumns[3], std::to_string(cells.created - cellsBefore.created)},
            {kColumns[4], std::to_string(cells.alive)},
        }};
        BenchmarkTable::addRow(std::format("{}, {}", name, phase), gpu.getFrameTimes(), columns);
    }

    // A finger drags the content up, or back down, across most of the view in the first frames of every fling and lets go, which flings it.
    static void fling(core::Engine& engine, const math::Rect2D& area, int step, bool back = false) {
        const math::Vec2 start{area.getCenter().x, back ? area.getTop() + 60.0F : area.getBottom() - 60.0F};
        const math::Vec2 moved = start + math::Vec2{0.0F, (back ? 180.0F : -180.0F) * static_cast<float>(step)};
        if (step == 0) {
            touch(engine, platform::Event::Type::TouchBegan, start);
        } else if (step < kDragFrames) {
            touch(engine, platform::Event::Type::TouchMoved, moved);
        } else if (step == kDragFrames) {
            touch(engine, platform::Event::Type::TouchEnded, moved);
        }
    }

    static void touch(core::Engine& engine, platform::Event::Type type, math::Vec2 point) {
        platform::Event event;
        event.type = type;
        event.touchCount = 1;
        event.touches[0] = {.id = 1, .position = engine.getService<graphics::Viewport>().toFramebuffer(point + engine.getService<graphics::Viewport>().getVisibleRect().getMin()), .changed = true};
        engine.handleEvent(event);
    }
};

thread_local bool UiBenchmark::HeapMeter::measuring = false;
std::unordered_map<void*, std::size_t> UiBenchmark::HeapMeter::blocks;

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &UiBenchmark::run);
}

} // namespace haylen::bench

// The standard names the replaceable allocation functions, so the benchmark replaces them here, and they only forward to the meter and to `malloc` and `free`. The array and nothrow forms are replaced too, since a sanitizer that replaces the forms a program leaves out reports a block of its own allocator that this `free` releases.
void* operator new(std::size_t size) {
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        haylen::bench::UiBenchmark::HeapMeter::record(memory, size);
        return memory;
    }

    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return operator new(size);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    void* memory = std::malloc(size == 0 ? 1 : size);
    haylen::bench::UiBenchmark::HeapMeter::record(memory, size);
    return memory;
}

void* operator new[](std::size_t size, const std::nothrow_t& tag) noexcept {
    return operator new(size, tag);
}

void operator delete(void* memory) noexcept {
    haylen::bench::UiBenchmark::HeapMeter::forget(memory);
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    operator delete(memory);
}

void operator delete[](void* memory) noexcept {
    operator delete(memory);
}

void operator delete[](void* memory, std::size_t) noexcept {
    operator delete(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept {
    operator delete(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept {
    operator delete(memory);
}
