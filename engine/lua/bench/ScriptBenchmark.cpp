#include <cstdio>
#include <filesystem>
#include <memory>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkModule.hpp"
#include "support/BenchmarkProgram.hpp"

namespace haylen::bench {

// Runs the Lua sprite package on the headless platform, where no GPU paces the frames, so the rows it prints through the module `benchmark` are the CPU cost of Lua updating and drawing many sprites through tables, a float buffer and a sprite batch, of each kind of call into the engine, of hearing the hits of 2D physics, of moving many 3D nodes one by one and through a list of the tree and of running many components of Lua.
class ScriptBenchmark final {
  public:
    // The Lua application of the package with the module `benchmark`, which installs before `source/main.lua` runs.
    class Application final : public core::Application {
      public:
        void configurePlugins(core::PluginSet& set) override {
            application.configurePlugins(set);
        }
        void configure(core::AppConfig& config) override {
            application.configure(config);
        }
        void start(core::Engine& engine) override {
            engine.getService<lua::ScriptPlugin>().addModule(std::make_unique<BenchmarkModule>());
            application.start(engine);
        }
        void stop(core::Engine& engine) override {
            application.stop(engine);
        }

      private:
        lua::Application application;
    };

    static int run(const std::filesystem::path& folder) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-lua-benchmark");
        const std::shared_ptr<io::Package> package = io::Package::open(folder);
        core::Engine& engine = app.play(package, [] { return std::make_unique<Application>(); });

        while (engine.isRunning() && engine.getError() == nullptr) {
            engine.frame(1.0 / 60.0);
        }

        const bool failed = engine.getError() != nullptr;
        engine.stop();
        return failed ? 1 : 0;
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "Usage: \"haylen-lua-benchmark <package folder>\".\n");
        return 2;
    }

    return ScriptBenchmark::run(argv[1]);
}

} // namespace haylen::bench
