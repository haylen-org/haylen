#pragma once

#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TaskHandle.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// The shader packages of 3D that an app carries in the folder `haylen-shaders` of its package, the ones that the features of 3D it declares need, which the 3D graphics plugin starts reading on the I/O pool when it starts, so no frame reads or parses a package. Each package reads its index alone, and the code of a program decodes on the queue of preparations the first time a view needs it. The renderer, its effects and the effects of plugins take the packages by name.
class Shaders3D final {
  public:
    explicit Shaders3D(Features3D declared);

    // Starts reading every package that the features need on the I/O pool.
    void load(core::Engine& engine);

    [[nodiscard]] const Features3D& getFeatures() const noexcept {
        return features;
    }

    // Whether every package that started reading finished, read or failed.
    [[nodiscard]] bool isLoaded() const;

    // The package of the name, such as `mesh3d` or `tone3d-aces`, which waits for its read while it has not finished, without reading on the calling thread, except on a platform without threads besides the frame thread, where the wait runs the read. Throws `std::invalid_argument` with the sentence that names the feature of 3D to declare for a package that the features of the app leave out, and `std::runtime_error` for a package that the package of the app lacks or that does not read.
    [[nodiscard]] const graphics::Shader& get(std::string_view name) const;

  private:
    // A package that reads on the I/O pool, with the read or the sentence of its failure once it finished.
    struct Entry {
        core::TaskHandle task;
        bool finished = false;
        graphics::Shader shader;
        std::string failure;
    };

    // What the reads share with the tasks that run them, which outlives the plugin while a read runs.
    struct State {
        mutable std::mutex mutex;
        mutable std::condition_variable finished;
        std::map<std::string, Entry, std::less<>> entries;
    };

    Features3D features;
    std::shared_ptr<State> state = std::make_shared<State>();
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
