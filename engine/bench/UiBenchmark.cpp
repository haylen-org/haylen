#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkTable.hpp"
#include "support/BenchmarkProgram.hpp"

namespace haylen::bench {

// Flings collections of a hundred thousand items of three types on the headless platform, in a list and in a grid, through its null device or offscreen through the device that `--graphics-api` names, and prints the CPU time of a frame and the time of the GPU where the device measures it, with the items bound, the binder calls and the cells created, then the same counts for frames at rest. Then it opens an editor of a hundred thousand lines, flings its lines and types into it.
class UiBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-ui-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        for (const auto& [path, text] : {std::pair<std::string, std::string_view>{"haylen.json", R"({"name": "UI Benchmark", "identifier": "com.haylen.app.uibenchmark"})"}, {"source/main.lua", ""}}) {
            files.emplace(path, std::vector<std::uint8_t>(text.begin(), text.end()));
        }

        const auto package = std::make_shared<io::MemoryPackage>("ui-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        gpu.printDevice(engine);
        BenchmarkTable::printTitles("Layout and phase", kColumns);
        measure(engine, gpu, "list", kList, [](std::size_t index) { return index % 50 == 0 ? "header" : index % 3 == 0 ? "detail" : "plain"; }, "detail");
        measure(engine, gpu, "grid", kGrid, [](std::size_t index) { return index % 40 == 0 ? "header" : index % 7 == 0 ? "wide" : "tile"; }, "tile");
        measureEditor(engine, gpu);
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
    static constexpr int kOpenRuns = 10;
    static constexpr int kTypeFrames = 300;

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

    // A finger drags the content up across most of the view in the first frames of every fling and lets go, which flings it.
    static void fling(core::Engine& engine, const math::Rect2D& area, int step) {
        const math::Vec2 start{area.getCenter().x, area.getBottom() - 60.0F};
        const math::Vec2 moved = start - math::Vec2{0.0F, 180.0F * static_cast<float>(step)};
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

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &UiBenchmark::run);
}

} // namespace haylen::bench
