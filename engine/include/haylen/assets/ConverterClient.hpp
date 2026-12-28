// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `39f420aa51cf7dfcd38b64be4a53b2488134054b6ae68091cd427f8c28823037`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/assets/AssetClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::assets {

// The client of the interface `haylen.assets.Converter`, which calls the table of its provider. Turns the files of a format into files that an existing asset type reads, such as an image of a studio into a KTX2 texture or a scene of an editor into a GLB model, so their loads keep the options, the cache, the value and the reloads of that type. The asset manager reads each file on the I/O pool, and the converter runs on a thread of the task pool, or on the frame thread for a load that answers at once, so it keeps no state of a file. The converter stays valid while it is added.
class ConverterClient final {
  public:
    // The next bytes of a converted file.
    struct Chunk {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_CONVERTER_CHUNK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Converter.Chunk";

        std::span<const std::byte> data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsConverterChunk toC(const Chunk& value) noexcept {
            HaylenAssetsConverterChunk result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Chunk fromC(const HaylenAssetsConverterChunk& value) noexcept {
            Chunk result;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.assets.Converter";

    ConverterClient() = default;
    explicit ConverterClient(HaylenObject object) noexcept : table(static_cast<const HaylenAssetsConverterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->convert == nullptr) {
            return "the function \"convert\"";
        }
        return {};
    }

    void convert(haylen::io::PackageReaderClient file, const AssetClient::Request& request, HaylenSink chunks) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release<haylen::io::PackageReaderClient>(file.getObject());
        });
        // clang-format on
        const HaylenAssetsAssetRequest requestValue = AssetClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->convert(self, file.getObject(), &requestValue, chunks, failure.getError());
        failure.check(code, kName, "convert");
    }

  private:
    const HaylenAssetsConverterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::assets
