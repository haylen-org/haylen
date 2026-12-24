#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"
#include "varn/runtime/Runtime.h"

namespace haylen::bench {

// Times the base of the engine on the headless platform: the frame loop, events, owners, timers, tweens, jobs and asset loading, and prints the average time of each run.
class CoreBenchmark final {
  public:
    static int run() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-core-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        const auto add = [&files](const std::string& path, std::string_view text) { files.insert_or_assign(path, std::vector<std::uint8_t>(text.begin(), text.end())); };
        add("haylen.json", R"({"name": "Core Benchmark", "identifier": "com.haylen.app.corebenchmark"})");
        add("source/main.lua", "");

        for (int index = 0; index < kAssets; ++index) {
            add("content/data/item-" + std::to_string(index) + ".json", R"({"name": "item", "stats": {"attack": 12, "defense": 7}, "tags": ["melee", "rare"]})");
        }

        const auto package = std::make_shared<io::MemoryPackage>("core-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        BenchmarkTable::printTitles("Measurement");
        std::string failure;
        try {
            measureFrames(engine);
            measureEvents(engine);
            measureOwners(engine);
            measureTimers();
            measureTweens();
            measureLuaTweens(engine);
            measureJobs(engine);
            measureAssets(engine);
        } catch (const std::exception& error) {
            failure = error.what();
        }

        if (failure.empty() && engine.getError() != nullptr) {
            failure = engine.getError()->what();
        }

        if (!failure.empty()) {
            std::fprintf(stderr, "%s\n", failure.c_str());
        }

        engine.stop();
        return failure.empty() ? 0 : 1;
    }

  private:
    // The event of the measures of the bus, which C++ and Lua listeners hear.
    struct BenchmarkPulse {
        int amount = 0;

        static void describe(core::TypeBuilder<BenchmarkPulse>& type) {
            type.name("BenchmarkPulse").category(core::TypeDescriptor::Category::Event).field<&BenchmarkPulse::amount>("amount");
        }
    };

    struct Box {
        double x = 0.0;
        core::LifetimeSource lifetime{};
    };

    static constexpr int kAssets = 1000;
    static constexpr int kTimers = 10000;
    static constexpr int kTweens = 10000;
    static constexpr int kListeners = 100;
    static constexpr double kFrameSeconds = 1.0 / 60.0;

    // The jobs come back through the event loop, which the benchmark polls with the largest budget of a frame.
    static constexpr std::chrono::nanoseconds kPollBudget = std::chrono::milliseconds(8);

    static void runLua(core::Engine& engine, const std::string& source) {
        lua::Runtime::runChunk(engine.getService<lua::ScriptPlugin>().getState(), source, "=benchmark");
    }

    static void measureFrames(core::Engine& engine) {
        BenchmarkTable::measure("frame of an app at rest", 2000, [&engine] { engine.frame(kFrameSeconds); });
        runLua(engine, R"(
            local scene = require('haylen.scene')
            local counter = {value = 0}
            scene.push({update = function(self, dt) counter.value = counter.value + dt end, render = function() end})
        )");
        engine.frame(kFrameSeconds);
        BenchmarkTable::measure("frame of an app with a Lua scene", 2000, [&engine] { engine.frame(kFrameSeconds); });
        runLua(engine, "require('haylen.scene').clear()");
    }

    static void measureEvents(core::Engine& engine) {
        engine.getTypes().add<BenchmarkPulse>();
        core::EventBus& bus = engine.getEvents();
        std::uint64_t calls = 0;
        std::vector<core::Connection> connections;
        for (int index = 0; index < kListeners; ++index) {
            connections.push_back(bus.on<BenchmarkPulse>([&calls](const BenchmarkPulse& pulse, core::EventBus::Event&) { calls += static_cast<std::uint64_t>(pulse.amount); }));
        }

        // clang-format off
        BenchmarkTable::measure("emit to 100 C++ listeners, 1000 times", 20, [&bus] {
            for (int emit = 0; emit < 1000; ++emit) {
                static_cast<void>(bus.emit(BenchmarkPulse{.amount = 1}));
            }
        });
        // clang-format on

        for (core::Connection& connection : connections) {
            connection.disconnect();
        }

        runLua(engine, R"(
            local events = require('haylen.events')
            benchmarkCalls = 0
            for index = 1, 100 do
                events.on('benchmarkLua', function(amount) benchmarkCalls = benchmarkCalls + amount end)
                events.on('benchmarkPulse', function(pulse) benchmarkCalls = benchmarkCalls + pulse.amount end)
            end
        )");
        BenchmarkTable::measure("emit from Lua to 100 Lua listeners, 1000 times", 20, [&engine] { runLua(engine, "local events = require('haylen.events') for emit = 1, 1000 do events.emit('benchmarkLua', 1) end"); });
        // clang-format off
        BenchmarkTable::measure("emit from C++ to 100 Lua listeners, 1000 times", 20, [&bus] {
            for (int emit = 0; emit < 1000; ++emit) {
                static_cast<void>(bus.emit(BenchmarkPulse{.amount = 1}));
            }
        });
        // clang-format on
        runLua(engine, R"(
            local signal = require('haylen.signal')
            benchmarkSignal = signal.newSignal()
            for index = 1, 100 do
                benchmarkSignal:connect(function(amount) benchmarkCalls = benchmarkCalls + amount end)
            end
        )");
        BenchmarkTable::measure("signal emit to 100 Lua listeners, 1000 times", 20, [&engine] { runLua(engine, "for emit = 1, 1000 do benchmarkSignal:emit(1) end"); });
    }

    // Owners end what they hold when they are collected, which the frame queue finishes at the end of the frame.
    static void measureOwners(core::Engine& engine) {
        // clang-format off
        BenchmarkTable::measure("1000 owned listeners, timers and tweens created and ended", 20, [&engine] {
            runLua(engine, R"(
                local events = require('haylen.events')
                local timer = require('haylen.timer')
                local tween = require('haylen.tween')
                for index = 1, 1000 do
                    local owner = {x = 0}
                    events.on('benchmarkOwned', function() end, {owner = owner})
                    timer.after(10, function() end, {owner = owner})
                    tween.to(owner, 10, {x = 1}, {owner = owner})
                end
                collectgarbage()
                collectgarbage()
            )");
            engine.frame(kFrameSeconds);
        });
        // clang-format on
    }

    static void measureTimers() {
        core::FrameClock clock(1.0 / 60.0, 0.25);
        core::TimerScheduler timers;
        std::uint64_t fired = 0;
        for (int index = 0; index < kTimers; ++index) {
            static_cast<void>(timers.every(10.0F + static_cast<float>(index), [&fired] { ++fired; }));
        }

        // clang-format off
        BenchmarkTable::measure("update 10000 waiting timers", 200, [&clock, &timers] {
            clock.advance(kFrameSeconds);
            timers.count(clock);
            timers.fire(clock);
        });
        // clang-format on

        core::TimerScheduler due;
        for (int index = 0; index < kTimers; ++index) {
            static_cast<void>(due.every(0.0F, [&fired] { ++fired; }));
        }

        // clang-format off
        BenchmarkTable::measure("update 10000 timers that fire every frame", 20, [&clock, &due] {
            clock.advance(kFrameSeconds);
            due.count(clock);
            due.fire(clock);
        });
        // clang-format on
    }

    static void measureTweens() {
        core::FrameClock clock(1.0 / 60.0, 0.25);
        core::TweenManager tweens;
        std::vector<Box> boxes(kTweens);
        for (Box& box : boxes) {
            auto tween = std::make_shared<core::PropertyTween>(1000.0F);
            // clang-format off
            tween->addTrack(std::make_unique<core::PropertyTrack>(box.lifetime.getLifetime(), std::vector<std::string>{"x"},
                [&box] { return core::Variant::fromNumber(box.x); },
                [&box](const core::Variant& value) {
                    box.x = value.getNumber();
                    return true;
                },
                core::TweenProperty::to(core::Variant::fromNumber(100.0))));
            // clang-format on
            tweens.add(std::move(tween));
        }

        // clang-format off
        BenchmarkTable::measure("update 10000 native tweens", 200, [&clock, &tweens] {
            clock.advance(kFrameSeconds);
            tweens.update(clock);
        });
        // clang-format on
    }

    // Tweens of Lua tables write their fields through Lua, and a tween with an owner asks the owner for its process mode on every update.
    static void measureLuaTweens(core::Engine& engine) {
        runLua(engine, R"(
            local tween = require('haylen.tween')
            boxes = {}
            for index = 1, 1000 do
                boxes[index] = {x = 0}
                tween.to(boxes[index], 1000, {x = 1})
            end
        )");
        BenchmarkTable::measure("frame with 1000 tweens of Lua tables", 200, [&engine] { engine.frame(kFrameSeconds); });
        runLua(engine, R"(
            local tween = require('haylen.tween')
            local scene = require('haylen.scene')
            tween.cancelAll()
            level = {}
            scene.push(level)
            for index = 1, 1000 do
                tween.to(boxes[index], 1000, {x = 1}, {owner = level})
            end
        )");
        engine.frame(kFrameSeconds);
        BenchmarkTable::measure("frame with 1000 tweens of Lua tables owned by a scene", 200, [&engine] { engine.frame(kFrameSeconds); });
        runLua(engine, "require('haylen.tween').cancelAll() require('haylen.scene').clear()");
        engine.frame(kFrameSeconds);
    }

    static void measureJobs(core::Engine& engine) {
        core::JobSystem& jobs = engine.getJobs();
        // clang-format off
        BenchmarkTable::measure("1000 jobs from the frame thread to a worker and back", 20, [&jobs] {
            int completed = 0;
            for (int index = 0; index < 1000; ++index) {
                jobs.run([index] { return index * 2; }, [&completed](core::Result<int>) { ++completed; });
            }

            while (completed < 1000) {
                jobs.poll(kPollBudget);
            }
        });
        // clang-format on

        std::vector<float> values(1000000, 1.0F);
        // clang-format off
        BenchmarkTable::measure("parallelFor over a million values", 100, [&jobs, &values] {
            // clang-format off
            jobs.parallelFor(0, values.size(), 4096, [&values](std::size_t begin, std::size_t end) {
                for (std::size_t index = begin; index < end; ++index) {
                    values[index] = values[index] * 1.0001F + 0.5F;
                }
            });
            // clang-format on
        });
        // clang-format on
    }

    static void measureAssets(core::Engine& engine) {
        assets::Manager& assets = engine.getAssets();
        // clang-format off
        BenchmarkTable::measure("1000 JSON assets loaded in the background", 5, [&engine, &assets] {
            int loaded = 0;
            std::string failure;
            std::vector<assets::Handle<std::shared_ptr<const core::Json>>> held;
            held.reserve(kAssets);
            for (int index = 0; index < kAssets; ++index) {
                const auto& handle = held.emplace_back(assets.loadAsync<std::shared_ptr<const core::Json>>("json", "data/item-" + std::to_string(index) + ".json"));
                // clang-format off
                handle.onDone([&loaded, &failure](const assets::Handle<std::shared_ptr<const core::Json>>& done) {
                    if (const assets::LoadError* error = done.getError(); error != nullptr && failure.empty()) {
                        failure = error->what();
                    }

                    ++loaded;
                }, {});
                // clang-format on
            }

            while (loaded < kAssets) {
                engine.frame(kFrameSeconds);
            }

            if (!failure.empty()) {
                throw std::runtime_error("An asset of the benchmark failed to load: " + failure);
            }

            held.clear();
            static_cast<void>(assets.releaseUnused());
        });
        // clang-format on
        // clang-format off
        BenchmarkTable::measure("1000 JSON assets loaded on the frame thread", 5, [&assets] {
            std::vector<std::shared_ptr<const core::Json>> held;
            held.reserve(kAssets);
            for (int index = 0; index < kAssets; ++index) {
                held.push_back(assets.load<std::shared_ptr<const core::Json>>("json", "data/item-" + std::to_string(index) + ".json"));
            }

            held.clear();
            static_cast<void>(assets.releaseUnused());
        });
        // clang-format on
    }
};

int BenchmarkProgram::run(int, char**) {
    return CoreBenchmark::run();
}

} // namespace haylen::bench
