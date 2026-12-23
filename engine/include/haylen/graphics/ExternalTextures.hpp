#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::graphics {

class Device;
class ExternalTexture;

// The external textures that an engine draws, which the graphics plugin uploads at the start of every frame from the newest frames of their producers, such as videos and the native streams of plugins, and for which it asks a frame while one of them holds a new frame. Every method runs on the frame thread.
class ExternalTextures final {
  public:
    static constexpr std::string_view kService = "haylen.graphics.ExternalTextures";

    ExternalTextures() = default;
    ~ExternalTextures();

    ExternalTextures(const ExternalTextures&) = delete;
    ExternalTextures& operator=(const ExternalTextures&) = delete;

    // Uploads the texture at the start of every frame until the owner ends or the connection is disconnected, which a blocked connection skips. A texture that several owners add uploads once a frame, while one of them holds it.
    core::Connection add(std::shared_ptr<ExternalTexture> texture, core::Lifetime owner);

    [[nodiscard]] bool hasNewFrame() const;

    // Uploads the newest frame of every texture that holds a new one. The listeners of a frame may add more textures, which wait for the next frame. Throws the first failure of a texture once every other texture updated.
    void update(Device& device);

    // Uploads the pixels of every texture again, for a GPU device that replaced a lost one.
    void refill(Device& device);

    // Lets go of the GPU textures and the listeners of every texture when the engine stops, and keeps no entry.
    void clear();

    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

  private:
    // A texture and the link of its connection, which ends once the entry leaves or its owner ends.
    struct Entry final : core::Connection::Link {
        ExternalTextures* textures = nullptr;
        std::shared_ptr<ExternalTexture> texture;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return textures != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    std::vector<std::shared_ptr<Entry>> entries;
    std::vector<std::shared_ptr<Entry>> updating;
};

} // namespace haylen::graphics
