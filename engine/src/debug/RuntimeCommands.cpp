#include "debug/RuntimeCommands.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/debug/Console.hpp"
#include "haylen/debug/ObjectAccount.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/EmbeddedRuntimesPlugin.hpp"

namespace haylen::debug {

std::string RuntimeCommands::describe(core::Engine& engine) {
    const platform::EmbeddedRuntimesPlugin* plugin = engine.findService<platform::EmbeddedRuntimesPlugin>();
    const std::vector<std::shared_ptr<platform::EmbeddedRuntime>> runtimes = plugin != nullptr ? plugin->getRuntimes() : std::vector<std::shared_ptr<platform::EmbeddedRuntime>>{};
    if (runtimes.empty()) {
        return "The app runs no other app inside it.";
    }

    std::string text;
    for (const std::shared_ptr<platform::EmbeddedRuntime>& runtime : runtimes) {
        const math::Vec2 size = runtime->getSize();
        text += std::format("{}{} {}, {} by {} at {}, \"{}\"", text.empty() ? "" : "\n", runtime->getId(), core::EnumNames<platform::EmbeddedRuntime::State>::name(runtime->getState()), size.x, size.y, runtime->getPixelDensity(), runtime->getWindowRequests().title);
        for (const ObjectAccount::Entry& leak : runtime->getLeaks()) {
            text += std::format("\n  Left {} \"{}\"", leak.count, leak.name);
        }
    }

    return text;
}

void RuntimeCommands::run(core::Engine& engine, std::int64_t id, std::string line, const core::Lifetime& owner) {
    const platform::EmbeddedRuntimesPlugin* plugin = engine.findService<platform::EmbeddedRuntimesPlugin>();
    const std::shared_ptr<platform::EmbeddedRuntime> runtime = plugin != nullptr && id > 0 ? plugin->find(static_cast<std::uint64_t>(id)) : nullptr;
    if (runtime == nullptr) {
        throw std::invalid_argument(std::format("No embedded app has the number {}. The command \"runtimes\" lists them.", id));
    }

    // clang-format off
    runtime->runCommand(std::move(line), [id](const Console::Result& result) {
        if (result.ok) {
            core::Log::info("Embedded app {}: {}", id, result.output);
        } else {
            core::Log::warning("Embedded app {}: {}", id, result.output);
        }
    }, owner);
    // clang-format on
}

} // namespace haylen::debug
