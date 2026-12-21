#include "ui/VideoLibrary.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/VideoPlugin.hpp"

namespace haylen::ui {

VideoLibrary::VideoLibrary(core::Engine& owner) : engine(owner) {}

// The videos of views go with the UI, since no node of a view that stays can show them any more.
VideoLibrary::~VideoLibrary() {
    for (const Entry& entry : entries) {
        release(entry.video);
    }
}

std::shared_ptr<graphics::Video> VideoLibrary::open(std::string_view path, const graphics::Video::Options& options, const core::Lifetime& lifetime) {
    graphics::VideoPlugin* plugin = engine.findService<graphics::VideoPlugin>();
    if (plugin == nullptr) {
        throw std::runtime_error("The video view plays videos through the video plugin \"haylen.video\", which the app removed. Keep the plugin in the \"engine\" section of \"haylen.json\".");
    }

    std::erase_if(entries, [](const Entry& entry) { return entry.video.expired(); });
    std::shared_ptr<graphics::Video> video = plugin->create(engine, path, options);
    const std::weak_ptr<graphics::Video> weak = video;
    entries.push_back({.video = weak, .ending = core::ScopedConnection(lifetime.onEnd([this, weak] { release(weak); }))});
    return video;
}

void VideoLibrary::close(const graphics::Video& video) {
    const auto found = std::ranges::find_if(entries, [&video](const Entry& entry) { return entry.video.lock().get() == &video; });
    if (found == entries.end()) {
        return;
    }

    const std::weak_ptr<graphics::Video> weak = found->video;
    entries.erase(found);
    release(weak);
}

void VideoLibrary::release(const std::weak_ptr<graphics::Video>& video) {
    const std::shared_ptr<graphics::Video> held = video.lock();
    graphics::VideoPlugin* plugin = engine.findService<graphics::VideoPlugin>();
    if (held && plugin != nullptr) {
        plugin->release(*held);
    }
}

} // namespace haylen::ui
