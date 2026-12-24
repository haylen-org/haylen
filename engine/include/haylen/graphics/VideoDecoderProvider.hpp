// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `b62ea6c5b72e03845f4670ea8db0f40cd19a4c387dcf14ed4c72ae475a06c0bd`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VideoDecoderClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.VideoDecoder`, whose object fills the table of the contract with the functions of the class.
class VideoDecoderProvider {
  public:
    virtual ~VideoDecoderProvider() = default;

    VideoDecoderProvider(const VideoDecoderProvider&) = delete;
    VideoDecoderProvider& operator=(const VideoDecoderProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VideoDecoderClient getClient() noexcept {
        return VideoDecoderClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VideoDecoderProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VideoDecoderProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void listExtensions(HaylenSink extensions) noexcept = 0;
    [[nodiscard]] virtual bool recognizes(haylen::io::PackageReaderClient file) = 0;
    [[nodiscard]] virtual haylen::platform::VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) = 0;

  protected:
    VideoDecoderProvider() = default;

  private:
    static void listExtensionsEntry(void* self, HaylenSink extensions) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<VideoDecoderProvider*>(self)->listExtensions(extensions); });
    }

    static HaylenResult recognizesEntry(void* self, HaylenObject file, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::require(file, VideoDecoderClient::kName, "recognizes", "file");
            *result = static_cast<VideoDecoderProvider*>(self)->recognizes(haylen::io::PackageReaderClient(file));
        });
        // clang-format on
    }

    static HaylenResult openEntry(void* self, HaylenObject file, HaylenString path, HaylenObject* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractArguments::require(file, VideoDecoderClient::kName, "open", "file");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file);
            });
            *result = static_cast<VideoDecoderProvider*>(self)->open(haylen::io::PackageReaderClient(file), haylen::core::ContractValues::fromC(path)).getObject();
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenGraphicsVideoDecoderTable& getTable() noexcept {
        static constexpr HaylenGraphicsVideoDecoderTable table{.listExtensions = &VideoDecoderProvider::listExtensionsEntry, .recognizes = &VideoDecoderProvider::recognizesEntry, .open = &VideoDecoderProvider::openEntry};
        return table;
    }
};

} // namespace haylen::graphics
