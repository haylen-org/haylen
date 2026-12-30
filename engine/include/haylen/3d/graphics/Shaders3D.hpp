#pragma once

#include <array>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::io {
class Package;
}

namespace haylen::graphics3d {

// The shader packages of 3D that an app carries in the folder `haylen-shaders` of its package, the ones that the features of 3D it declares need, which start reading on the I/O pool once the app uses 3D, so an app that never draws 3D reads none and no frame reads or parses a package. Each package reads its index alone, and the code of a program decodes on the queue of preparations the first time a view needs it. The renderer, its effects and the effects of plugins take the packages by name.
class Shaders3D final {
  public:
    // The surface shaders of the engine that apps give their materials, by the name that `getSurface` takes, with the package of each.
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 12> kSurfaces{{
        {"bend", "bend3d"},
        {"effects", "effects3d"},
        {"energy", "energy3d"},
        {"foliage", "foliage3d"},
        {"fur", "fur3d"},
        {"impostor", "impostor3d"},
        {"particle", "particle3d"},
        {"retro", "retro3d"},
        {"terrain", "terrain3d"},
        {"trail", "trail3d"},
        {"vertexAnimation", "vertexanimation3d"},
        {"water", "water3d"},
    }};

    // Reads the packages from the package of the app through the I/O pool of the job system for the graphics device, which all outlive it.
    Shaders3D(Features3D declared, const io::Package& source, core::JobSystem& workers, graphics::Device& graphicsDevice);

    // Starts reading every package that the features need on the I/O pool, once: the renderer calls it for its first view, group, capture or anchor, and the module `haylen.graphics3d` when a script first requires it, so an app reads the packages while it loads its 3D and a C++ app may call it while it loads.
    void preload() const;

    [[nodiscard]] const Features3D& getFeatures() const noexcept {
        return features;
    }

    // Whether every package that the features need finished reading, read or failed, which is false until `preload` starts the reads. A package of the network counts once its code arrived too, and a surface shader of the engine only once the app asked for it with `get` or `getSurface`, so the views wait while it comes. Throws `std::runtime_error` once with the reason for a package that could not come.
    [[nodiscard]] bool isLoaded() const;

    // Whether the index of the packages is still on its way, without which `get` cannot answer before a frame, and starts bringing it. It is false for an app without 3D.
    [[nodiscard]] bool isWaitingForIndex() const;

    // The package of the name, such as `mesh3d` or `tone3d-aces`, which starts the reads as `preload` does and waits for the read of its package while it has not finished, without reading on the calling thread, except on a platform without threads besides the frame thread, where the wait runs the read. Throws `std::invalid_argument` with the sentence that names the feature of 3D to declare for a package that the features of the app leave out, and `std::runtime_error` for a package that the package of the app lacks, that does not read or that has not arrived, such as one that only a frame asks for before `isLoaded` answers true.
    [[nodiscard]] const graphics::Shader& get(std::string_view name) const;

    // The package of the name as `get` returns it, for a caller that reads what it declares and draws nothing with it, so its code stays where it is.
    [[nodiscard]] const graphics::Shader& getDeclared(std::string_view name) const;

    // The surface shader of the engine of the name, such as `water` or `terrain`, which a material takes as its shader. Throws `std::invalid_argument` for a name that `kSurfaces` does not hold, and as `get` does.
    [[nodiscard]] const graphics::Shader& getSurface(std::string_view name) const;

    // The name of the package that the shader is, such as `fur3d`, or nothing for a shader of the app or of a plugin.
    [[nodiscard]] std::optional<std::string_view> findName(const graphics::Shader& shader) const;

  private:
    // A package that reads on the I/O pool, with the read or the sentence of its failure once it finished. A package whose header has not arrived waits and reads again. The code of one that the app draws with, which is every package but the surface shaders that it did not ask for, arrives after its index where the packages come from the network.
    struct Entry {
        core::TaskHandle task;
        bool finished = false;
        bool waiting = false;
        bool wanted = true;
        bool arrived = false;
        bool remote = false;
        graphics::Shader shader;
        std::string failure;
    };

    // Opens a package of 3D, whose surface shader starts with the values of the preset of its name.
    [[nodiscard]] static graphics::Shader open(const io::Package& source, const std::string& path, std::string_view name);

    // What the reads share with the tasks that run them, which outlives the plugin while a read runs.
    struct State {
        mutable std::mutex mutex;
        mutable std::condition_variable finished;
        bool started = false;

        // Whether everything that the app draws with arrived, so a frame asks no package again.
        bool settled = false;
        std::map<std::string, Entry, std::less<>> entries;
    };

    void schedule(const std::string& name, Entry& entry) const;
    static void read(State& shared, const io::Package& source, const std::string& name);
    [[nodiscard]] static std::string getPath(std::string_view name);
    [[nodiscard]] static bool isSurface(std::string_view name) noexcept;

    // Asks after the code of a read package and tells whether it is there, with the reason in the entry when it could not come.
    [[nodiscard]] bool bringCode(Entry& entry) const;
    [[nodiscard]] const graphics::Shader& find(std::string_view name, bool draws) const;

    Features3D features;
    const io::Package& package;
    core::JobSystem& jobs;
    graphics::Device& device;
    std::shared_ptr<State> state = std::make_shared<State>();
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
