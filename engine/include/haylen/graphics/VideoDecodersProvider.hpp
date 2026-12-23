// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `783fb1093f4cbb20e25e686766ba318ac651b370f573d1c44484f1fa6788c4d4`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/graphics/VideoDecoderClient.hpp"
#include "haylen/graphics/VideoDecodersClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::graphics {

// The base of an implementation of `haylen.graphics.VideoDecoders`, whose object fills the table of the contract with the functions of the class.
class VideoDecodersProvider {
  public:
    virtual ~VideoDecodersProvider() = default;

    VideoDecodersProvider(const VideoDecodersProvider&) = delete;
    VideoDecodersProvider& operator=(const VideoDecodersProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] VideoDecodersClient getClient() noexcept {
        return VideoDecodersClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static VideoDecodersProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<VideoDecodersProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(VideoDecoderClient decoder, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle decoder) = 0;
    [[nodiscard]] virtual haylen::platform::VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) = 0;

  protected:
    VideoDecodersProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideoDecodersClient::kName, "add", {}}, [&] { *result = static_cast<VideoDecodersProvider*>(self)->add(VideoDecoderClient(decoder), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle decoder, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, VideoDecodersClient::kName, "remove", {}}, [&] { static_cast<VideoDecodersProvider*>(self)->remove(decoder); });
    }

    static HaylenResult openEntry(void* self, HaylenObject file, HaylenString path, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<VideoDecodersProvider*>(self)->open(haylen::io::PackageReaderClient(file), haylen::core::ContractValues::fromC(path)).getObject(); });
    }

    [[nodiscard]] static const HaylenGraphicsVideoDecodersTable& getTable() noexcept {
        static constexpr HaylenGraphicsVideoDecodersTable table{.add = &VideoDecodersProvider::addEntry, .remove = &VideoDecodersProvider::removeEntry, .open = &VideoDecodersProvider::openEntry};
        return table;
    }
};

} // namespace haylen::graphics
