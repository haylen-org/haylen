#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/AtlasModel3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class Engine;
} // namespace haylen::core

namespace haylen::nodes {
class World;
} // namespace haylen::nodes

namespace haylen::graphics3d {

class Graphics3DPlugin;
class Model3D;
class RenderWorld3D;

// Draws models of 3D as pictures for a game of 2D, such as the characters of a board that sprites draw. The models stand in a world of the atlas, under its lights and seen from one angle without perspective, and each one draws into a cell of its own of the textures of the atlas, its pages, over a transparent background. A cell draws again only in the frames in which its model changed, such as while a clip plays. `Graphics3DPlugin::createModelAtlas` makes an atlas, which draws until it is destroyed.
class ModelAtlas3D final {
  public:
    // One meter of the models spans `unitsPerMeter` units of the design along the view. The camera looks down by `pitch` radians, from 0 at the side of the models to a quarter turn over them, and stands `yaw` radians around them from their front. The pictures hold `resolution` pixels for each pixel of the screen that they cover at their size, and a page is `pageSize` pixels wide and high, or as large as a model that needs more. The samples, the tone mapping and the exposure are those of a camera, and the atlas starts from the camera of the settings of the app for the ones that it leaves out.
    struct Options {
        float unitsPerMeter = 100.0F;
        float pitch = math::Math::kPi / 6.0F;
        float yaw = 0.0F;
        float resolution = 1.0F;
        int pageSize = 1024;
        std::optional<int> samples{};
        std::optional<std::string> toneMapping{};
        std::optional<float> exposure{};

        // Throws `std::invalid_argument` for a size that is not above 0, a pitch outside 0 to a quarter turn and a number that is not finite.
        void check() const;
    };

    // The size of the picture of a model in units of the design, and how much larger than its file it stands. A model without a size takes a picture that holds it whole at any turn around the up axis, at rest and through every clip of the model.
    struct ModelOptions {
        std::optional<float> width{};
        std::optional<float> height{};
        float scale = 1.0F;

        // Throws `std::invalid_argument` for a number that is not finite and above 0.
        void check() const;
    };

    // Made by `Graphics3DPlugin::createModelAtlas`. The atlas ends with its owner and with the plugin.
    ModelAtlas3D(core::Engine& running, Graphics3DPlugin& plugin, Options value, const core::Lifetime& owner);
    ~ModelAtlas3D();

    ModelAtlas3D(const ModelAtlas3D&) = delete;
    ModelAtlas3D& operator=(const ModelAtlas3D&) = delete;

    // Adds a copy of a model, which stays until it is removed. The lights that a model brings are left out, since they would shine on its neighbors too, and its sounds start silent. Throws `std::invalid_argument` for options that `ModelOptions::check` refuses, a model without a mesh or with gaussian splats and a picture larger than the device draws, and `std::logic_error` once the atlas is destroyed.
    static AtlasModel3D addModel(const std::shared_ptr<ModelAtlas3D>& atlas, const Model3D& model, const ModelOptions& options);
    [[nodiscard]] std::size_t getModelCount() const noexcept;
    [[nodiscard]] std::size_t getPageCount() const noexcept;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The world whose tree holds the models, and its render world, whose lights and environment light every picture, with the light from the sky and the ground and the sun that the atlas starts with. An instance that the app adds to this world itself shows in no picture. Each throws `std::logic_error` once the atlas is destroyed.
    [[nodiscard]] nodes::World& getWorld() const;
    [[nodiscard]] const std::shared_ptr<RenderWorld3D>& getRenderWorld() const;
    [[nodiscard]] LightInstance3D getAmbient() const;
    [[nodiscard]] LightInstance3D getSun() const;

    // Whether the models hold still, without their clips and behaviors.
    [[nodiscard]] bool isPaused() const;
    void setPaused(bool value);

    // Lets the models and the pages go, and does nothing the second time.
    void destroy() noexcept;
    [[nodiscard]] bool isDestroyed() const noexcept {
        return !world;
    }

  private:
    friend class AtlasModel3D;
    friend class Graphics3DPlugin;

    struct Page;
    struct Entry;

    // Places the models again once the density of the screen changed, before the nodes hand their places to the world, and draws the cells that changed into their pages.
    void prepare();
    void draw();

    // Whether a model waits for its first picture, which the app shows only in a frame after it drew.
    [[nodiscard]] bool isDrawing() const noexcept;

    [[nodiscard]] float measureDensity() const noexcept;
    void placeAll();

    // The size of the picture of a model in pixels. Throws `std::invalid_argument` for one that the device cannot draw.
    [[nodiscard]] math::Vec2 measurePicture(const Entry& entry, float pixelsPerUnit) const;

    // Takes room for the picture of a model at the density of the pages, in the first page that has it or in a new one, and gives the room back.
    void take(Entry& entry);
    void give(Entry& entry);
    [[nodiscard]] Page& addPage(int side);
    void prunePages();

    // What the handles of the models read by the keys of their models.
    [[nodiscard]] const Entry& getEntry(std::uint64_t key) const;
    [[nodiscard]] nodes3d::Node3D getNode(std::uint64_t key) const;
    [[nodiscard]] graphics::Texture getTexture(std::uint64_t key) const;
    [[nodiscard]] AtlasModel3D::Sprite getSprite(std::uint64_t key) const;
    [[nodiscard]] bool contains(std::uint64_t key) const noexcept;
    void remove(std::uint64_t key);
    void silence(const Entry& entry, const Model3D& model) const;

    // Says which instance of the world shows in which cell, and draws the cells of a page that changed.
    void assignCells();
    void drawPage(Page& page);
    void checkLive() const;

    core::Engine& engine;
    Graphics3DPlugin& graphics;
    Options options;
    Camera3D camera;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<RenderWorld3D> renderWorld;
    LightInstance3D ambient;
    LightInstance3D sun;
    std::vector<std::unique_ptr<Page>> pages;

    // The models by the keys of the nodes that hold them in their places.
    std::unordered_map<std::uint64_t, std::unique_ptr<Entry>> entries;

    // The pixels of the pages for each unit of the design.
    float density = 0.0F;
    core::Connection ending;
    core::Connection stopping;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics3d
