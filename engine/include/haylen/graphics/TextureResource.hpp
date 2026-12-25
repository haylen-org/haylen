#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class ContentCopy;
class Device;
class StreamedTexture;
class TextureCompressor;
class TextureSimulation;
class TextureUploads;
struct DeviceState;

// The GPU objects behind a texture handle, which renderers read to bind the texture and which go to the graveyard of the device when the last handle goes away. The debug statistics count textures and render target images apart, with the bytes of their pixels. Only the graphics device makes and changes them.
class TextureResource final {
  public:
    static debug::ObjectCounter& textures;
    static debug::ObjectCounter& targets;

    explicit TextureResource(debug::ObjectCounter& kind = textures) noexcept : tracked(kind) {}

    TextureResource(const TextureResource&) = delete;
    TextureResource& operator=(const TextureResource&) = delete;

    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }
    [[nodiscard]] gpu::Device::Sampler getSampler() const noexcept {
        return sampler;
    }

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }
    [[nodiscard]] std::uint32_t getId() const noexcept {
        return id;
    }
    [[nodiscard]] const Texture::Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] gpu::Device::PixelFormat getFormat() const noexcept {
        return format;
    }

    // Whether the device filters the format of the texture. A texture that it samples only without filtering, such as one of 32-bit floats on many devices, reaches a shader through a texture of the sample type `unfilterable_float` alone.
    [[nodiscard]] bool isFilterable() const noexcept {
        return filterable;
    }

    // Throws `std::invalid_argument` unless the device filters the format of the texture, with the name of the texture that a renderer filters, such as `The dirt of a bloom`.
    void requireFilterable(std::string_view name) const;

    [[nodiscard]] gpu::Device::TextureType getType() const noexcept {
        return type;
    }

    // The layers of the image as the GPU device counts them, the faces of cubes and the slices of a volume included, and its mip levels.
    [[nodiscard]] int getLayers() const noexcept {
        return layers;
    }
    [[nodiscard]] int getMipLevels() const noexcept {
        return mipLevels;
    }
    [[nodiscard]] bool isView() const noexcept {
        return viewed != nullptr;
    }
    [[nodiscard]] bool isDynamic() const noexcept {
        return dynamic;
    }

    // Whether the image of the texture is a frame of a buffer of the platform that a producer outside the engine fills, such as a camera, which the GPU samples without a copy until an image of pixels replaces it.
    [[nodiscard]] bool isFrame() const noexcept {
        return frame;
    }
    [[nodiscard]] bool isStorage() const noexcept {
        return viewed != nullptr ? viewed->storage : storage;
    }

    // Whether the image of the texture takes the blocks that a compression encodes on the GPU, which nothing else changes.
    [[nodiscard]] bool takesBlocks() const noexcept {
        return blocks;
    }

    // Whether the texture reads its larger levels from its file as draws ask for them. Its image then holds the levels from the first loaded one on alone, while its size and its mip levels are those of the file.
    [[nodiscard]] bool isStreamed() const noexcept {
        return streamed != nullptr;
    }

    // The mip level of the texture that the first level of its image holds, which is 0 for a texture that holds every level.
    [[nodiscard]] int getLoadedLevel() const noexcept {
        return loadedLevel;
    }

    // The sparse image of a texture whose draws ask with `Device::requestTiles`, whose tiles hold pixels only where the table names them. The table splits the texture into rows of cells, 8 in a word from its lowest bits on, and each cell of 4 bits names the finest mip level that a lookup inside it may read, with every smaller one. A lookup finds its cell with the fraction of its texture coordinates times the cells that the texture covers, which end inside the last column and row.
    struct Tiles {
        gpu::Device::Image image{};
        std::span<const std::uint32_t> table;
        int columns = 0;
        int rows = 0;
        float width = 0.0F;
        float height = 0.0F;
    };

    // The sparse image once its small levels are there, or nothing, which leaves the draws with `getImage`. It holds for the frame.
    [[nodiscard]] std::optional<Tiles> getTiles() const noexcept;

    // The first mip level of the texture that a view shows, and 0 for a texture that is no view.
    [[nodiscard]] int getBaseMipLevel() const noexcept {
        return baseMipLevel;
    }

    // The texture whose image a view shows, or the texture itself.
    [[nodiscard]] const TextureResource& getViewed() const noexcept {
        return viewed != nullptr ? *viewed : *this;
    }

    // Grows with every change of the pixels that reaches the texture from the CPU, an update of a dynamic texture or an image that replaces its own, so a renderer that keeps what it drew with the texture knows when it changed.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return viewed != nullptr ? viewed->revision : revision;
    }

    // The region of a layer whose pixels wait for their upload, or nothing while none do. An update of the layer before that upload reads the pixels of this region too, so what writes only a part of them fills both.
    [[nodiscard]] std::optional<gpu::Device::Region> getWaitingRegion(int layer) const {
        const StagedLayer& waiting = staged.at(static_cast<std::size_t>(layer));
        return waiting.pending ? std::optional(waiting.region) : std::nullopt;
    }

    // Whether the GPU may write the pixels of the texture in any frame, as it draws an image of a render target and dispatches write a storage texture.
    [[nodiscard]] bool isTarget() const noexcept {
        return viewed != nullptr ? viewed->target : target;
    }

    // Whether the texture shows a state of a `TextureSimulation`, whose image changes with each step.
    [[nodiscard]] bool isSimulated() const noexcept {
        return simulated;
    }

    // Whether its pixels went with a lost GPU device and nothing brought them back since.
    [[nodiscard]] bool isEmptied() const noexcept {
        return viewed != nullptr ? viewed->emptied : emptied;
    }

    // Whether every pixel is known to be opaque, which only a texture made from a prepared image knows and which holds until its pixels change or go with a lost GPU device.
    [[nodiscard]] bool isOpaque() const noexcept {
        return viewed != nullptr ? viewed->isOpaque() : opaque && !emptied;
    }

    // Whether the colors of the texture are multiplied by their alpha, as canvases leave them in the image of a render target, while any other texture holds its colors as they are.
    [[nodiscard]] bool isPremultiplied() const noexcept {
        return isTarget() && !isStorage() && !isSimulated();
    }
    [[nodiscard]] std::string_view getPath() const noexcept {
        return path;
    }
    [[nodiscard]] std::string_view getLabel() const noexcept {
        return label;
    }

    // The bytes of GPU memory that the texture holds, with the samples and the attachments without a texture of the render target of its first color, as the debug statistics count them.
    [[nodiscard]] std::size_t getBytes() const noexcept {
        return tracked.getBytes();
    }

  private:
    friend class Device;
    friend class StreamedTexture;
    friend class TextureCompressor;
    friend class TextureSimulation;
    friend class TextureUploads;
    friend struct DeviceState;

    // Pixels that changed, row after row from an offset of the staged pixels of their layer on.
    struct StagedPatch {
        gpu::Device::Region region{};
        std::size_t offset = 0;
    };

    // The pixels of the first mip level of one layer that changed since the last upload, in patches from the oldest to the newest, whose pixels win where two of them share some, and the smallest region that holds them all, while the layer waits for it.
    struct StagedLayer {
        gpu::Device::Region region{};
        std::vector<StagedPatch> patches;
        std::vector<std::uint8_t> pixels;

        // The pixels that the patches hold, those that several of them share counted for each, and whether any two may share one.
        std::size_t area = 0;
        bool layered = false;

        // The patches that stayed when the shared pixels left last.
        std::size_t settled = 0;
        bool pending = false;
    };

    // The texture that a view shows a range of, which lives as long as its views and goes to the graveyard after them.
    std::shared_ptr<TextureResource> viewed;
    GpuObject<gpu::Device::Image> image;
    gpu::Device::Sampler sampler;
    int width = 0;
    int height = 0;
    std::uint32_t id = 0;
    Texture::Options options{};
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;
    bool filterable = true;
    bool target = false;
    bool storage = false;
    bool simulated = false;
    bool blocks = false;
    int baseMipLevel = 0;

    // The range that a view was made with, of which it shows what the image of its texture holds.
    gpu::Device::ViewDesc asked{};
    std::uint64_t revision = 0;
    gpu::Device::TextureType type = gpu::Device::TextureType::Flat;
    int layers = 1;
    int mipLevels = 1;

    // What streams the levels of the texture, the first level that its image holds, and the most pixels of the screen that its whole width covers in a draw of the frame, which is infinite for a draw that asks for every level. Views that cull at once on several threads ask for the same texture.
    std::shared_ptr<StreamedTexture> streamed;
    int loadedLevel = 0;
    std::atomic<float> askedPixels{0.0F};

    std::string path;
    std::string label;

    // The frame of the graphics device until whose end a renderer keeps the texture alive, which keeps it once however many draws use it.
    std::uint64_t retainedFrame = 0;

    // A dynamic texture changes in place, and keeps the pixels that changed in each layer since the last upload until the device sends them. The staging memory stays while the texture changes every frame, such as a video, and goes after a frame without a change. A texture whose image the GPU fills with its smaller mip levels generates them after each upload of its first level, and a texture of layers made from pixels goes through the same upload once.
    bool dynamic = false;
    bool frame = false;
    bool generatesMipmaps = false;
    bool pending = false;
    std::uint64_t uploadedAt = 0;
    std::vector<StagedLayer> staged;

    // The pixels of the first level of a texture that keeps them while the GPU generates its smaller levels, whose image starts without pixels.
    std::shared_ptr<const ContentCopy> content;

    bool emptied = false;
    bool opaque = false;
    debug::TrackedObject tracked;
};

} // namespace haylen::graphics
