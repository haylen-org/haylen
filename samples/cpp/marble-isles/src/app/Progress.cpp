#include "app/Progress.hpp"

#include <format>

#include "haylen/core/Json.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/storage/Preferences.hpp"
#include "haylen/storage/StoragePlugin.hpp"

namespace marble {

using haylen::core::Json;
using haylen::storage::StoragePlugin;

void Progress::define(haylen::core::PluginDefinition& definition) {
    definition.setId("marble.progress");
    definition.setName("Progress of Haylen Marble");
    definition.setVersion("1.0.0");
    definition.require(StoragePlugin::kService, storageObject);
    definition.provide(*this);
}

void Progress::start(haylen::core::Engine& engine) {
    app = &engine;
}

Progress::Best Progress::getBest(std::string_view course) const {
    const Json stored = app->getService<StoragePlugin>().getPreferences().get(std::format("best.{}", course), Json::object());
    Best best;
    best.finished = stored.value("finished", false);
    best.everyCoin = stored.value("everyCoin", false);
    best.fast = stored.value("fast", false);
    if (stored.contains("time")) {
        best.time = stored.at("time").get<float>();
    }

    return best;
}

bool Progress::add(std::string_view course, const Run& run) {
    const Best before = getBest(course);
    const bool isFastest = !before.time || run.getTime() < *before.time;
    const Json best{
        {"finished", true},
        {"everyCoin", before.everyCoin || run.hasEveryCoin()},
        {"fast", before.fast || run.isFast()},
        {"time", isFastest ? run.getTime() : *before.time},
    };

    haylen::storage::Preferences& preferences = app->getService<StoragePlugin>().getPreferences();
    preferences.set(std::format("best.{}", course), best);

    // clang-format off
    static_cast<void>(preferences.saveAsync([](const haylen::core::Result<void>& saved) {
        if (!saved.isOk()) {
            haylen::core::Log::error("The best time was not saved. {}", saved.getFailure().message);
        }
    }, getLifetime()));
    // clang-format on
    return isFastest;
}

} // namespace marble
