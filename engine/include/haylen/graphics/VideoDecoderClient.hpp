// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `18b86bdd4c688877c48078f56807b731fdfb89b7f49ddedd6711818983b128c2`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/VideoReaderClient.hpp"

namespace haylen::graphics {

// The client of the interface `haylen.graphics.VideoDecoder`, which calls the table of its provider. Decodes the video files of one format, such as a format that a plugin adds or decodes in its own way, which `VideoDecoders` holds. Any thread calls a decoder, so it keeps no state of a file, and each file that it opens gets a reader of its own.
class VideoDecoderClient final {
  public:
    // One extension of the files of the format.
    struct Extension {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_VIDEO_DECODER_EXTENSION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.VideoDecoder.Extension";

        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsVideoDecoderExtension toC(const Extension& value) noexcept {
            HaylenGraphicsVideoDecoderExtension result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.text = haylen::core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static Extension fromC(const HaylenGraphicsVideoDecoderExtension& value) noexcept {
            Extension result;
            result.text = haylen::core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.VideoDecoder";

    VideoDecoderClient() = default;
    explicit VideoDecoderClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsVideoDecoderTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->listExtensions == nullptr) {
            return "the function \"listExtensions\"";
        }
        if (table->recognizes == nullptr) {
            return "the function \"recognizes\"";
        }
        if (table->open == nullptr) {
            return "the function \"open\"";
        }
        return {};
    }

    void listExtensions(HaylenSink extensions) const noexcept {
        table->listExtensions(self, extensions);
    }

    [[nodiscard]] bool recognizes(haylen::io::PackageReaderClient file) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->recognizes(self, file.getObject(), &result, failure.getError());
        failure.check(code, kName, "recognizes");
        return result;
    }

    [[nodiscard]] haylen::platform::VideoReaderClient open(haylen::io::PackageReaderClient file, std::string_view path) const {
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, file.getObject(), haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<haylen::platform::VideoReaderClient>(result, kName, "open");
        return haylen::platform::VideoReaderClient(result);
    }

  private:
    const HaylenGraphicsVideoDecoderTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
