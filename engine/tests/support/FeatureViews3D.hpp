#pragma once

#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Anchor3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Capabilities3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::test {
class EngineFixture;

// Draws a world of 3D that uses every feature of the capabilities of the renderer, and every effect and antialiasing that a camera can name, and compares what its views drew with less with what the capabilities told before. It holds the same on a simulated device and on a real one.
class FeatureViews3D final {
  public:
    // Which devices a camera traces its paths on. The program of the paths takes a software GPU minutes to compile, so a test on real devices draws that camera only where the renderer cannot trace, and the tests of the path tracer cover the others.
    enum class Tracing { Everywhere, WhereUnsupported };

    explicit FeatureViews3D(EngineFixture& engine, Tracing paths = Tracing::Everywhere);

    // Draws the views for a few frames and returns a sentence for each feature, effect and antialiasing whose state the views contradict.
    [[nodiscard]] std::vector<std::string> findDisagreements();

    // Plays frames until every view came to rest: the image of the paths holds its samples, the light of the live probes settled and no view waits for a worker, so every later frame draws the same. Returns false when that took longer than a device may take to compile the programs.
    [[nodiscard]] bool rest();

  private:
    using Support = graphics3d::Capabilities3D::Support;

    // The kinds, or the names of the effects and the antialiasings, that the views drew with less, each with its reason.
    using Reduced = std::set<std::pair<std::string, std::string>>;

    static constexpr int kSize = 64;
    static constexpr int kFrames = 3;

    // The samples of the image of the paths, few enough to come to rest in a few frames.
    static constexpr int kPathSamples = 2;

    void addSurfaces();
    void addLights();
    void addCameras();
    [[nodiscard]] bool hasTracedCamera() const;
    void addSplats();
    void render(core::Engine& engine) const;
    [[nodiscard]] bool isResting() const;

    // Compares the state of one feature with what the views drew with less, whose reason is that of the feature that it builds on where that one does not run at all.
    static void compare(const std::string& name, const Support& support, const Reduced& reduced, std::vector<std::string>& disagreements);

    EngineFixture& fixture;
    Tracing tracing;
    graphics3d::Capabilities3D capabilities;
    std::shared_ptr<graphics3d::RenderWorld3D> world = std::make_shared<graphics3d::RenderWorld3D>();
    std::vector<graphics3d::Camera3D> cameras;
    std::shared_ptr<graphics3d::Anchor3D> anchor;
    graphics::RenderTarget target;
};

} // namespace haylen::test
