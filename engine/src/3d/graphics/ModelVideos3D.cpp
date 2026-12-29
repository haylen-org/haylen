#include "3d/graphics/ModelVideos3D.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/graphics/VideoPlugin.hpp"

namespace haylen::graphics3d {

ModelVideos3D::~ModelVideos3D() {
    for (const std::shared_ptr<Playing>& playing : models) {
        close(*playing);
    }
}

void ModelVideos3D::add(const Model3D& model, const nodes3d::Node3D& root) {
    if (model.getVideos().empty() || engine.findService<graphics::VideoPlugin>() == nullptr) {
        return;
    }

    std::shared_ptr<Playing> playing = findPlaying(model);
    if (!playing) {
        playing = std::make_shared<Playing>();
        for (const Model3D::Video& source : model.getVideos()) {
            playing->players.push_back(open(model.getFile(), source));
        }

        models.push_back(playing);
    }

    ++playing->copies;
    copies.emplace(ModelRoot3D::of(root), Copy{.root = root, .playing = std::move(playing)});
}

// The videos of a model are known by the texture of the first one, which they hold, so no other model takes their place.
std::shared_ptr<ModelVideos3D::Playing> ModelVideos3D::findPlaying(const Model3D& model) const {
    const std::span<const Model3D::Video> videos = model.getVideos();
    if (videos.empty()) {
        return nullptr;
    }

    const auto held = std::ranges::find_if(models, [&videos](const std::shared_ptr<Playing>& playing) { return playing->players.front().picture == videos.front().texture; });
    return held != models.end() ? *held : nullptr;
}

ModelVideos3D::Player ModelVideos3D::open(const std::string& file, const Model3D::Video& source) {
    graphics::VideoPlugin& plugin = engine.getService<graphics::VideoPlugin>();
    const graphics::Video::Options options{.muted = true, .loop = source.source.loop, .autoplay = source.source.autoplay, .target = source.texture};
    const std::shared_ptr<graphics::VideoFile>& content = source.source.file;
    std::shared_ptr<graphics::Video> video = content->getReader() ? plugin.create(engine, content, options) : plugin.create(engine, content->getPath(), options);
    if (source.source.playhead > 0.0F) {
        video->setTime(source.source.playhead);
    }

    // clang-format off
    video->failed.connect([file, name = content->getPath()](const core::Failure& failure) {
        core::Log::warning("The model \"{}\" shows a still picture in place of its video \"{}\", which does not play on this device: {}", file, name, failure.message);
    }, {.owner = lifetime.getLifetime()});
    // clang-format on
    return {.picture = source.texture, .texture = source.source.texture, .video = std::move(video)};
}

// The plugin of the videos closes them itself once it stops.
void ModelVideos3D::close(const Playing& playing) {
    graphics::VideoPlugin* plugin = engine.findService<graphics::VideoPlugin>();
    if (plugin == nullptr) {
        return;
    }

    for (const Player& player : playing.players) {
        plugin->release(*player.video);
    }
}

// The old videos close once the new ones took their time from them.
void ModelVideos3D::reload(const Model3D& previous, const Model3D& current, std::span<const nodes3d::Node3D> roots) {
    const std::shared_ptr<Playing> before = findPlaying(previous);
    std::erase(models, before);
    std::erase_if(copies, [&before](const auto& entry) { return entry.second.playing == before; });
    for (const nodes3d::Node3D& root : roots) {
        add(current, root);
    }

    if (!before) {
        return;
    }

    if (const std::shared_ptr<Playing> after = findPlaying(current)) {
        for (const Player& player : after->players) {
            const auto same = std::ranges::find(before->players, player.texture, &Player::texture);
            if (same == before->players.end()) {
                continue;
            }

            player.video->setTime(same->video->getTime());
            player.video->setVolume(same->video->getVolume());
            player.video->setMuted(same->video->isMuted());
            if (same->video->isPlaying()) {
                player.video->play();
            } else {
                player.video->pause();
            }
        }
    }

    close(*before);
}

void ModelVideos3D::update() {
    ++frame;
    // clang-format off
    const std::size_t left = std::erase_if(copies, [](const auto& entry) {
        const bool gone = !entry.second.root.isValid();
        entry.second.playing->copies -= gone ? 1 : 0;
        return gone;
    });
    // clang-format on

    if (left == 0) {
        return;
    }

    // clang-format off
    std::erase_if(models, [this](const std::shared_ptr<Playing>& playing) {
        if (playing->copies > 0) {
            return false;
        }

        close(*playing);
        return true;
    });
    // clang-format on
}

std::vector<std::shared_ptr<graphics::Video>> ModelVideos3D::getVideos(const ModelRoot3D& root) const {
    std::vector<std::shared_ptr<graphics::Video>> videos;
    if (const Playing* playing = find(root)) {
        for (const Player& player : playing->players) {
            videos.push_back(player.video);
        }
    }

    return videos;
}

double ModelVideos3D::getPlayhead(const ModelRoot3D& root, std::size_t texture) const {
    const graphics::Video* video = findVideo(root, texture);
    return video != nullptr ? video->getTime() : 0.0;
}

// A copy keeps the lead while it moved a playhead in this frame or in the one before.
void ModelVideos3D::setPlayhead(const ModelRoot3D& root, std::size_t texture, double seconds) {
    Playing* playing = find(root);
    if (playing == nullptr || (playing->leader != ModelRoot3D{} && playing->leader != root && playing->ledFrame + 1 >= frame)) {
        return;
    }

    playing->leader = root;
    playing->ledFrame = frame;
    for (const Player& player : playing->players) {
        if (player.texture == texture && player.video->getState() != graphics::Video::State::Failed && !player.video->isReleased()) {
            player.video->follow(seconds);
        }
    }
}

bool ModelVideos3D::isLooping(const ModelRoot3D& root, std::size_t texture) const {
    const graphics::Video* video = findVideo(root, texture);
    return video != nullptr && video->isLooping();
}

void ModelVideos3D::setLooping(const ModelRoot3D& root, std::size_t texture, bool value) {
    if (Playing* playing = find(root)) {
        for (const Player& player : playing->players) {
            if (player.texture == texture) {
                player.video->setLoop(value);
            }
        }
    }
}

ModelVideos3D::Playing* ModelVideos3D::find(const ModelRoot3D& root) const {
    const auto found = copies.find(root);
    return found != copies.end() ? found->second.playing.get() : nullptr;
}

const graphics::Video* ModelVideos3D::findVideo(const ModelRoot3D& root, std::size_t texture) const {
    const Playing* playing = find(root);
    if (playing == nullptr) {
        return nullptr;
    }

    const auto found = std::ranges::find(playing->players, texture, &Player::texture);
    return found != playing->players.end() ? found->video.get() : nullptr;
}

} // namespace haylen::graphics3d
