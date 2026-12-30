#include "support/ContentParsers.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "content/crypto/SigningKey.hpp"
#include "content/format/Catalog.hpp"
#include "content/format/ChannelDescriptor.hpp"
#include "content/format/ChunkRecord.hpp"
#include "content/format/Manifest.hpp"
#include "content/format/PartialRecord.hpp"
#include "content/format/ShardHeader.hpp"
#include "content/format/ShardIndex.hpp"
#include "content/format/StoreEntry.hpp"
#include "content/format/StoreState.hpp"
#include "haylen/content/Error.hpp"
#include "support/ReleaseFixture.hpp"

namespace haylen::test {

const std::vector<content::VerifyingKey>& ContentParsers::getTrustedKeys() {
    static const std::vector<content::VerifyingKey> trusted{content::SigningKey(ReleaseFixture::makeKey(101)).getVerifyingKey()};
    return trusted;
}

const content::KeyRing& ContentParsers::getKeys() {
    // clang-format off
    static const content::KeyRing keys = [] {
        content::KeyRing ring;
        ring.add(ReleaseFixture::makeKey(1));
        return ring;
    }();
    // clang-format on
    return keys;
}

void ContentParsers::parse(std::span<const std::uint8_t> input) {
    if (input.empty()) {
        return;
    }

    const std::span<const std::uint8_t> bytes = input.subspan(1);
    try {
        switch (input.front() % 9) {
        case 0:
            if (bytes.size() >= content::ChunkRecord::kHeaderSize) {
                static_cast<void>(content::ChunkRecord::parse(bytes.first<content::ChunkRecord::kHeaderSize>()));
            }

            break;
        case 1:
            if (bytes.size() >= content::ShardHeader::kSize) {
                static_cast<void>(content::ShardHeader::parse(bytes.first<content::ShardHeader::kSize>(), bytes.size()));
            }

            break;
        case 2:
            static_cast<void>(content::ShardIndex::parse(bytes, content::ShardHeader::kSize, std::uint64_t{1} << 40));
            break;
        case 3: {
            const content::Catalog catalog = content::Catalog::parse({bytes.begin(), bytes.end()}, 4);
            for (std::uint64_t index = 0; index < catalog.getFileCount(); ++index) {
                const content::Catalog::File file = catalog.getFile(index);
                static_cast<void>(catalog.findFile(file.path));
                static_cast<void>(catalog.findFolder(file.path));

                if (file.size > 0) {
                    static_cast<void>(catalog.findPart(file, file.size - 1));
                }

                for (std::uint64_t part = file.firstPart; part < file.firstPart + file.partCount; ++part) {
                    if (!catalog.getChunk(catalog.getPart(part).chunk).isFor(gpu::Language::Port) && !file.path.ends_with(content::Catalog::kShaderSuffix)) {
                        throw std::logic_error("The catalog leaves a part of the file \"" + std::string(file.path) + "\" out on some devices, and only shader packages have such parts.");
                    }
                }
            }

            break;
        }
        case 4:
            static_cast<void>(content::Manifest::read({bytes.begin(), bytes.end()}, getTrustedKeys()).decryptCatalog(getKeys()));
            break;
        case 5:
            static_cast<void>(content::ChannelDescriptor::read(bytes, getTrustedKeys()));
            break;
        case 6:
            static_cast<void>(content::StoreState::parse(bytes));
            break;
        case 7:
            if (bytes.size() >= content::StoreEntry::kSize) {
                static_cast<void>(content::StoreEntry::parse(bytes.first<content::StoreEntry::kSize>()));
            }

            break;
        default:
            static_cast<void>(content::PartialRecord::parse(bytes));
            break;
        }
    } catch (const content::Error&) {}
}

} // namespace haylen::test
