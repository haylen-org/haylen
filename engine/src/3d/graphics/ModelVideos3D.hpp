#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

#include "3d/graphics/ModelRoot3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Video.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// The videos that the textures of models play, one for each texture of a file, which every copy of its model shares, as `KHR_texture_video` says. They open with the first copy of the model that a tree holds and close with the last one, play without sound unless the app gives them their sound back, and a file that the platform does not decode leaves the picture of its texture as it was and says so in the log. An app that leaves out the videos keeps those pictures.
class ModelVideos3D final {
  public:
    explicit ModelVideos3D(core::Engine& owner) noexcept : engine(owner) {}
    ~ModelVideos3D();

    ModelVideos3D(const ModelVideos3D&) = delete;
    ModelVideos3D& operator=(const ModelVideos3D&) = delete;

    // Plays the videos of a model for a copy of it, whose root the tree holds.
    void add(const Model3D& model, const nodes3d::Node3D& root);

    // Plays the videos of a file that hot reload read again for the copies of its model, in place of those of `previous`, each from the time that the video of the same texture showed.
    void reload(const Model3D& previous, const Model3D& current, std::span<const nodes3d::Node3D> roots);

    // Closes the videos of the models whose last copy left.
    void update();

    // The videos of the copy of the root, each once in the order of the textures of the file, and none for a copy of a model without videos.
    [[nodiscard]] std::vector<std::shared_ptr<graphics::Video>> getVideos(const ModelRoot3D& root) const;

    // The playhead in seconds and the loop of the video of a texture of the file, as the copy of the root shows them. A copy that names a texture without a video that plays reads 0 and `false` and changes nothing. The first copy that moves a playhead in a frame leads it, since every copy shows one video, and those of the others wait until it lets go.
    [[nodiscard]] double getPlayhead(const ModelRoot3D& root, std::size_t texture) const;
    void setPlayhead(const ModelRoot3D& root, std::size_t texture, double seconds);
    [[nodiscard]] bool isLooping(const ModelRoot3D& root, std::size_t texture) const;
    void setLooping(const ModelRoot3D& root, std::size_t texture, bool value);

  private:
    // A video with the texture of the file that it plays in. A texture that slots of both color spaces read plays two of them, which move together.
    struct Player {
        graphics::Texture picture;
        std::size_t texture = 0;
        std::shared_ptr<graphics::Video> video;
    };

    // The videos of one model, the count of its copies, and the copy that moved a playhead last, or none, with the frame it did.
    struct Playing {
        std::vector<Player> players;
        std::size_t copies = 0;
        ModelRoot3D leader{};
        std::uint64_t ledFrame = 0;
    };

    struct Copy {
        nodes3d::Node3D root;
        std::shared_ptr<Playing> playing;
    };

    [[nodiscard]] std::shared_ptr<Playing> findPlaying(const Model3D& model) const;
    [[nodiscard]] Player open(const std::string& file, const Model3D::Video& source);
    void close(const Playing& playing);
    [[nodiscard]] Playing* find(const ModelRoot3D& root) const;
    [[nodiscard]] const graphics::Video* findVideo(const ModelRoot3D& root, std::size_t texture) const;

    core::Engine& engine;
    core::LifetimeSource lifetime;
    std::vector<std::shared_ptr<Playing>> models;
    std::unordered_map<ModelRoot3D, Copy, ModelRoot3D::Hash> copies;
    std::uint64_t frame = 1;
};

} // namespace haylen::graphics3d
