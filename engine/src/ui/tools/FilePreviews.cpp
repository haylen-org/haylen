#include "haylen/ui/tools/FilePreviews.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/assets/Manager.hpp"

namespace haylen::ui {

class FilePreviews::Entry final : public core::Connection::Link {
  public:
    Entry(std::string assetType, View value, core::Lifetime lifetime) : type(std::move(assetType)), view(std::move(value)), owner(std::move(lifetime)) {}

    void disconnect() override {
        connected = false;
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return connected && !owner.isEnded();
    }
    void setBlocked(bool) override {
        throw std::logic_error("A view of file previews cannot be blocked. Disconnect it to remove it.");
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return false;
    }

    std::string type;
    View view;
    core::Lifetime owner;
    bool connected = true;
};

// The views of the engine last as long as the previews, so they need no owner.
FilePreviews::FilePreviews(const assets::Manager& manager) : assets(manager) {
    entries.push_back(std::make_shared<Entry>("texture", View{.kind = "imageView", .property = "image"}, core::Lifetime()));
    entries.push_back(std::make_shared<Entry>("vectorImage", View{.kind = "imageView", .property = "image"}, core::Lifetime()));
    entries.push_back(std::make_shared<Entry>("sound", View{.kind = "soundView", .property = "sound"}, core::Lifetime()));
    entries.push_back(std::make_shared<Entry>("video", View{.kind = "videoView", .property = "video"}, core::Lifetime()));
}

FilePreviews::~FilePreviews() = default;

core::Connection FilePreviews::add(std::string type, View view, core::Lifetime owner) {
    if (type.empty() || view.kind.empty() || view.property.empty()) {
        throw std::invalid_argument("A view of file previews needs the asset type of its files, the kind of its node and the property of the kind that takes the file.");
    }

    prune();
    auto entry = std::make_shared<Entry>(std::move(type), std::move(view), std::move(owner));
    entries.push_back(entry);
    return core::Connection(entry);
}

std::string FilePreviews::getType(std::string_view path) const {
    return assets.findTypeForPath(path);
}

const FilePreviews::View* FilePreviews::find(std::string_view type) const {
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if ((*entry)->isConnected() && (*entry)->type == type) {
            return &(*entry)->view;
        }
    }

    return nullptr;
}

void FilePreviews::prune() noexcept {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
}

} // namespace haylen::ui
