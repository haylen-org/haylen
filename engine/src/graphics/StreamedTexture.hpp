#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "graphics/TextureStream.hpp"
#include "haylen/graphics/StreamedResource.hpp"
#include "haylen/graphics/TextureImage.hpp"

namespace haylen::graphics {

class SparseTexture;
class TextureResource;

// A texture that streams its mip levels. Its image holds only the levels that are loaded, so a change of them makes a new image, which takes the place of the old one between frames under the same handle of the texture, while the old one goes to the graveyard.
class StreamedTexture final : public StreamedResource {
  public:
    explicit StreamedTexture(std::shared_ptr<const TextureStream> source) noexcept : stream(std::move(source)) {}

    // Gives a texture made of the small levels of a stream the size and the levels of the whole texture of the file, and returns what the device follows.
    [[nodiscard]] static std::shared_ptr<StreamedTexture> begin(const std::shared_ptr<TextureResource>& target, std::shared_ptr<const TextureStream> source);

    // Ends the streaming of a texture whose image another one replaces, and gives a texture that takes the image of another one what the other streams.
    static void end(TextureResource& target) noexcept;
    static void move(TextureResource& from, const std::shared_ptr<TextureResource>& to) noexcept;

    // The tiles of the sparse image that stands beside the levels, or null for a texture that has none.
    void setSparse(std::shared_ptr<SparseTexture> value) noexcept {
        sparse = std::move(value);
    }
    [[nodiscard]] const std::shared_ptr<SparseTexture>& getSparse() const noexcept {
        return sparse;
    }
    [[nodiscard]] const std::shared_ptr<const TextureStream>& getStream() const noexcept {
        return stream;
    }

    // Counts tiles that arrived as a change of the pixels of the texture.
    void noteTiles() noexcept;

    [[nodiscard]] Kind getKind() const noexcept override {
        return Kind::Texture;
    }
    [[nodiscard]] std::string_view getFile() const noexcept override {
        return stream->getFile();
    }
    [[nodiscard]] std::span<const Start> getStarts() const noexcept override {
        return stream->getStarts();
    }
    [[nodiscard]] std::shared_ptr<const void> hold() const noexcept override {
        return texture.lock();
    }

    [[nodiscard]] std::optional<std::size_t> takeRequest(std::size_t wanted) noexcept override;
    [[nodiscard]] std::unique_ptr<Load> makeLoad(std::size_t start) const override;
    void show(Device& device, std::size_t start, Load& load) override;
    void showSmallest(Device& device) override;
    [[nodiscard]] bool restore(Device& device) override;

  private:
    // The mip levels of a start.
    class Levels final : public Load {
      public:
        Levels(std::shared_ptr<const TextureStream> source, int first) noexcept : stream(std::move(source)), level(first) {}

        void read() override {
            bytes = stream->read(level);
        }
        [[nodiscard]] bool isWaiting(std::uint64_t offset) const noexcept override {
            return stream->isWaiting(offset);
        }
        void decode() override {
            image = stream->decode(bytes);
            bytes = {};
        }

        [[nodiscard]] const TextureImage& getImage() const noexcept {
            return *image;
        }

      private:
        std::shared_ptr<const TextureStream> stream;
        int level = 0;
        std::vector<std::uint8_t> bytes;
        std::optional<TextureImage> image;
    };

    // How far the size on the screen goes past the edge of a level before the smaller one is enough, as a share of a level, so a texture at the edge never goes back and forth.
    static constexpr float kMargin = 0.15F;

    [[nodiscard]] std::size_t findWanted(float pixels, std::size_t wanted) const noexcept;
    void show(Device& device, const TextureImage& levels, const Start& start);

    std::weak_ptr<TextureResource> texture;
    std::shared_ptr<const TextureStream> stream;
    std::shared_ptr<SparseTexture> sparse;
};

} // namespace haylen::graphics
