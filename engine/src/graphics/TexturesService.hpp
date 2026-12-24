#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "core/PendingCallbacks.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/TexturesProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics {
class ImageDecoders;
}

namespace haylen::graphics {

// The provider of `haylen.graphics.Textures`, which keeps the textures of plugins by their handles until they are released or their owners end.
class TexturesService final : public TexturesProvider {
  public:
    // Takes the engine, whose device makes the textures, and the decoders of image files, once the plugin starts.
    void start(core::Engine& owner, const ImageDecoders& imageDecoders);

    // Lets go of every texture and of every decode that runs, whose callback nothing invokes any more.
    void stop();

    // Returns the texture of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const Texture& get(HaylenHandle texture) const;

    // Hands a texture out under a handle of its own.
    [[nodiscard]] HaylenHandle add(const Texture& texture, HaylenOwner owner);

    // The options of a texture that the settings of the contract ask for, whose automatic values stay open for the device.
    [[nodiscard]] static Texture::Options toOptions(const TexturesClient::Settings& settings);

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const TexturesClient::Options& options) override;
    void decode(varn_dataview* encoded, const TexturesClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) override;
    [[nodiscard]] HaylenHandle createView(HaylenOwner owner, HaylenHandle texture, const TexturesClient::ViewOptions& options) override;
    void update(HaylenHandle texture, const TexturesClient::Update& update) override;
    void replace(HaylenHandle texture, const TexturesClient::Image& image) override;
    [[nodiscard]] TexturesClient::ImportState importImage(HaylenHandle texture, const gpu::PlatformFrame& frame, HaylenCallback released) override;
    [[nodiscard]] TexturesClient::Description describe(HaylenHandle texture) override;
    [[nodiscard]] std::uint64_t getGpuImage(HaylenHandle texture) override;
    void setLabel(HaylenHandle texture, std::string_view label) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle texture) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle texture) override;

  private:
    // What a decode makes once its image is there: a new texture, or another image for the texture that it goes into.
    struct Decode {
        Texture::Options options{};
        Texture into{};
        HaylenHandle handle = 0;
        core::Lifetime owner{};
        bool dynamic = false;
        std::string label;
    };

    [[nodiscard]] Device& getDevice() const noexcept;
    [[nodiscard]] Texture make(const TexturesClient::Options& options) const;
    void beginDecode(HaylenHandle waiting, varn_dataview* encoded, const TexturesClient::DecodeOptions& options, const core::Lifetime& owner);
    void finish(HaylenHandle callback, const Decode& decode, const core::JobSystem::Result<TextureImage>& image);
    [[nodiscard]] HaylenHandle take(const Decode& decode, const TextureImage& image);
    static void letGo(const core::ContractCallback& callback, std::uint64_t handle) noexcept;

    core::Engine* engine = nullptr;
    const ImageDecoders* decoders = nullptr;

    // Each texture stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<Texture>> textures{[](const std::shared_ptr<Texture>&) {}};
    core::PendingCallbacks decodes;
    core::LifetimeSource lifetime;
};

} // namespace haylen::graphics
