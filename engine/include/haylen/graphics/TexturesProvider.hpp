// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `b65a178bc8712ae71d8baaf5ba1e94e038e705ab91dedc429a4b1b81663a725f`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/PlatformFrame.hpp"
#include "haylen/graphics/TexturesClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.Textures`, whose object fills the table of the contract with the functions of the class.
class TexturesProvider {
  public:
    virtual ~TexturesProvider() = default;

    TexturesProvider(const TexturesProvider&) = delete;
    TexturesProvider& operator=(const TexturesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TexturesClient getClient() noexcept {
        return TexturesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TexturesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TexturesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TexturesClient getInner() const noexcept {
        return TexturesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const TexturesClient::Options& options) = 0;
    virtual void decode(varn_dataview* encoded, const TexturesClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) = 0;
    [[nodiscard]] virtual HaylenHandle createView(HaylenOwner owner, HaylenHandle texture, const TexturesClient::ViewOptions& options) = 0;
    virtual void update(HaylenHandle texture, const TexturesClient::Update& update) = 0;
    virtual void replace(HaylenHandle texture, const TexturesClient::Image& image) = 0;
    [[nodiscard]] virtual TexturesClient::ImportState importImage(HaylenHandle texture, const haylen::gpu::PlatformFrame& frame, HaylenCallback released) = 0;
    [[nodiscard]] virtual TexturesClient::Description describe(HaylenHandle texture) = 0;
    [[nodiscard]] virtual std::uint64_t getGpuImage(HaylenHandle texture) = 0;
    virtual void setLabel(HaylenHandle texture, std::string_view label) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle texture) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle texture) = 0;

  protected:
    TexturesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphicsTexturesOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS_TEXTURES_OPTIONS_TYPE, "haylen.graphics.Textures.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TexturesProvider*>(self)->getKnownChains(), TexturesClient::kName, "create");
            *result = static_cast<TexturesProvider*>(self)->create(owner, TexturesClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult decodeEntry(void* self, varn_dataview* encoded, const HaylenGraphicsTexturesDecodeOptions* options, HaylenOwner owner, HaylenCallback decoded, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "decode", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS_TEXTURES_DECODE_OPTIONS_TYPE, "haylen.graphics.Textures.DecodeOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_GRAPHICS_TEXTURES_DECODE_OPTIONS_TYPE) {
                static_cast<TexturesProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(decoded);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TexturesProvider*>(self)->getKnownChains(), TexturesClient::kName, "decode");
            const auto optionsValue = TexturesClient::DecodeOptions::fromC(*options);
            handed.pass();
            static_cast<TexturesProvider*>(self)->decode(encoded, optionsValue, owner, decoded);
        });
        // clang-format on
    }

    static HaylenResult createViewEntry(void* self, HaylenOwner owner, HaylenHandle texture, const HaylenGraphicsTexturesViewOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "createView", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS_TEXTURES_VIEW_OPTIONS_TYPE, "haylen.graphics.Textures.ViewOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TexturesProvider*>(self)->getKnownChains(), TexturesClient::kName, "createView");
            *result = static_cast<TexturesProvider*>(self)->createView(owner, texture, TexturesClient::ViewOptions::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult updateEntry(void* self, HaylenHandle texture, const HaylenGraphicsTexturesUpdate* update, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "update", {{update == nullptr ? nullptr : &update->header, HAYLEN_GRAPHICS_TEXTURES_UPDATE_TYPE, "haylen.graphics.Textures.Update"}}}, [&] {
            haylen::core::ContractChain::requireKnown(update->header.next, static_cast<TexturesProvider*>(self)->getKnownChains(), TexturesClient::kName, "update");
            static_cast<TexturesProvider*>(self)->update(texture, TexturesClient::Update::fromC(*update));
        });
        // clang-format on
    }

    static HaylenResult replaceEntry(void* self, HaylenHandle texture, const HaylenGraphicsTexturesImage* image, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "replace", {{image == nullptr ? nullptr : &image->header, HAYLEN_GRAPHICS_TEXTURES_IMAGE_TYPE, "haylen.graphics.Textures.Image"}}}, [&] {
            haylen::core::ContractChain::requireKnown(image->header.next, static_cast<TexturesProvider*>(self)->getKnownChains(), TexturesClient::kName, "replace");
            static_cast<TexturesProvider*>(self)->replace(texture, TexturesClient::Image::fromC(*image));
        });
        // clang-format on
    }

    static HaylenResult importImageEntry(void* self, HaylenHandle texture, const HaylenGpuPlatformFrame* frame, HaylenCallback released, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "importImage", {{frame == nullptr ? nullptr : &frame->header, HAYLEN_GPU_PLATFORM_FRAME_TYPE, "haylen.gpu.PlatformFrame"}}}, [&]() noexcept {
            if (frame != nullptr && frame->header.type == HAYLEN_GPU_PLATFORM_FRAME_TYPE) {
                static_cast<TexturesProvider*>(self)->releaseChain(frame->header.next);
            }
            haylen::core::ContractArguments::release(released);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(frame->header.next, static_cast<TexturesProvider*>(self)->getKnownChains(), TexturesClient::kName, "importImage");
            const auto frameValue = haylen::gpu::PlatformFrame::fromC(*frame);
            handed.pass();
            *result = static_cast<std::uint32_t>(static_cast<TexturesProvider*>(self)->importImage(texture, frameValue, released));
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle texture, HaylenGraphicsTexturesDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "describe", {}}, [&] { *result = TexturesClient::Description::toC(static_cast<TexturesProvider*>(self)->describe(texture)); });
    }

    static HaylenResult getGpuImageEntry(void* self, HaylenHandle texture, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "getGpuImage", {}}, [&] { *result = static_cast<TexturesProvider*>(self)->getGpuImage(texture); });
    }

    static HaylenResult setLabelEntry(void* self, HaylenHandle texture, HaylenString label, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "setLabel", {}}, [&] { static_cast<TexturesProvider*>(self)->setLabel(texture, haylen::core::ContractValues::fromC(label)); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle texture, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "getInstance", {}}, [&] { *result = static_cast<TexturesProvider*>(self)->getInstance(texture); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "fromInstance", {}}, [&] { *result = static_cast<TexturesProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle texture, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TexturesClient::kName, "release", {}}, [&] { static_cast<TexturesProvider*>(self)->release(texture); });
    }

    [[nodiscard]] static const HaylenGraphicsTexturesTable& getTable() noexcept {
        static constexpr HaylenGraphicsTexturesTable table{.create = &TexturesProvider::createEntry, .decode = &TexturesProvider::decodeEntry, .createView = &TexturesProvider::createViewEntry, .update = &TexturesProvider::updateEntry, .replace = &TexturesProvider::replaceEntry, .importImage = &TexturesProvider::importImageEntry, .describe = &TexturesProvider::describeEntry, .getGpuImage = &TexturesProvider::getGpuImageEntry, .setLabel = &TexturesProvider::setLabelEntry, .getInstance = &TexturesProvider::getInstanceEntry, .fromInstance = &TexturesProvider::fromInstanceEntry, .release = &TexturesProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics
