#include "haylen/3d/graphics/Shaders3D.hpp"

#include <algorithm>
#include <format>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MaterialPresets3D.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/port/Contract.hpp"

namespace haylen::graphics3d {

Shaders3D::Shaders3D(Features3D declared, const io::Package& source, core::JobSystem& workers) : features(declared), package(source), jobs(workers) {}

void Shaders3D::preload() const {
    // The reads that start wait for the lock until every entry is in place, so no read finds the entries while they grow.
    const std::scoped_lock lock(state->mutex);
    if (std::exchange(state->started, true)) {
        return;
    }

    for (const auto& [name, needed] : Features3D::kPackages) {
        if (features.findMissingPackage(name)) {
            continue;
        }

        const std::string path = std::format("{}/{}.shader", io::Path::kShadersDirectory, name);
        Entry& entry = state->entries[std::string(name)];
        if (!package.exists(path)) {
            entry.finished = true;
            entry.failure = std::format("The package of the app holds no \"{}\", the shaders of 3D that the app draws with, and no app that launched or embeds it brings them. Build the app or run it with \"haylen app run\", which gives its package the shaders of 3D that \"graphics3d.features\" in \"haylen.json\" declares.", path);
            continue;
        }

        // The header and the index of the package read by range on the I/O pool, and the code of its programs stays in the file until a view asks for them.
        // clang-format off
        entry.task = jobs.schedule([shared = state, &source = package, path, key = std::string(name)] {
            graphics::Shader shader;
            std::string failure;
            try {
                shader = open(source, path, key);
            } catch (const std::exception& exception) {
                failure = core::ExceptionText::describe(exception);
            }

            {
                const std::scoped_lock recording(shared->mutex);
                Entry& read = shared->entries.at(key);
                read.shader = std::move(shader);
                read.failure = std::move(failure);
                read.finished = true;
            }

            shared->finished.notify_all();
        }, {.owner = lifetime.getLifetime(), .pool = core::JobSystem::Pool::Io});
        // clang-format on
    }
}

graphics::Shader Shaders3D::open(const io::Package& source, const std::string& path, std::string_view name) {
    std::vector<graphics::Shader::Default> defaults;
    const auto surface = std::ranges::find(kSurfaces, name, &std::pair<std::string_view, std::string_view>::second);
    if (surface != kSurfaces.end()) {
        for (const MaterialPresets3D::Value& value : MaterialPresets3D::getDefaults(surface->first)) {
            defaults.push_back({.name = value.name, .numbers = value.getNumbers()});
        }
    }

    return graphics::Shader::open(source.openReader(path), path, defaults);
}

bool Shaders3D::isLoaded() const {
    if (!features.hasAny()) {
        return true;
    }

    const std::scoped_lock lock(state->mutex);
    return state->started && std::ranges::all_of(state->entries, [](const auto& entry) { return entry.second.finished; });
}

const graphics::Shader& Shaders3D::get(std::string_view name) const {
    if (const std::optional<std::string_view> missing = features.findMissingPackage(name)) {
        throw std::invalid_argument(features.describeMissing(*missing));
    }

    preload();
    std::unique_lock lock(state->mutex);
    const auto found = state->entries.find(name);
    if (found == state->entries.end()) {
        throw std::logic_error(std::format("The shaders of 3D \"{}\" never started reading.", name));
    }

    const Entry& entry = found->second;
    if (!entry.finished) {
        // A page runs every job on its one thread, so its wait runs the read, and a platform with workers reads there while the frame waits.
        if (!port::Contract::hasThreads()) {
            const core::TaskHandle task = entry.task;
            lock.unlock();
            task.wait();
            lock.lock();
        }

        state->finished.wait(lock, [&entry] { return entry.finished; });
    }

    if (!entry.failure.empty()) {
        throw std::runtime_error(entry.failure);
    }

    return entry.shader;
}

const graphics::Shader& Shaders3D::getSurface(std::string_view name) const {
    const auto found = std::ranges::find(kSurfaces, name, &std::pair<std::string_view, std::string_view>::first);
    if (found == kSurfaces.end()) {
        std::string names;
        for (const auto& [surface, shader] : kSurfaces) {
            const std::string_view joiner = names.empty() ? "" : surface == kSurfaces.back().first ? " and " : ", ";
            names += std::format("{}\"{}\"", joiner, surface);
        }

        throw std::invalid_argument(std::format("The engine has no surface shader \"{}\". The surface shaders are {}.", name, names));
    }

    return get(found->second);
}

std::optional<std::string_view> Shaders3D::findName(const graphics::Shader& shader) const {
    const std::scoped_lock lock(state->mutex);
    for (const auto& [name, entry] : state->entries) {
        if (entry.finished && entry.shader.isValid() && entry.shader == shader) {
            return name;
        }
    }

    return std::nullopt;
}

} // namespace haylen::graphics3d
