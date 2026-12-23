#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/CodeStore.hpp"
#include "gpu/PipelineKey.hpp"

namespace haylen::gpu {

class CodeStoreTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kNoLimit = std::numeric_limits<std::size_t>::max();

    [[nodiscard]] static PipelineKey makeKey(std::string_view text) {
        PipelineKey key;
        key.mix(text);
        return key;
    }

    [[nodiscard]] static CodeStore::Code makeCode(std::uint32_t format, std::size_t size) {
        return {.format = format, .bytes = std::vector<std::byte>(size, static_cast<std::byte>(format))};
    }

    [[nodiscard]] static std::vector<std::byte> makeBytes() {
        CodeStore store;
        store.add(makeKey("plane"), makeCode(3, 100));
        store.add(makeKey("sky"), makeCode(5, 7));
        return store.toBytes(kNoLimit);
    }
};

// The bytes come from the storage of the device, so a store that ends early, goes on past its end or counts more than it holds reads as an empty one and never reads outside of its bytes.
TEST_F(CodeStoreTest, ReadsDamagedBytesAsAnEmptyStore) {
    const std::vector<std::byte> whole = makeBytes();
    for (std::size_t size = 0; size < whole.size(); ++size) {
        // The copy ends where its bytes end, so the sanitizer of memory finds a read past them.
        const std::vector<std::byte> cut(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size));
        CodeStore store(cut);
        EXPECT_TRUE(store.toBytes(kNoLimit).empty()) << size;
    }

    std::vector<std::byte> longer = whole;
    longer.push_back(std::byte{0});
    EXPECT_TRUE(CodeStore(longer).toBytes(kNoLimit).empty());

    // The fields of the header and of the first entry: the signature, the count and the size of the code.
    for (const std::size_t offset : {std::size_t{0}, std::size_t{4}, std::size_t{28}}) {
        std::vector<std::byte> damaged = whole;
        for (std::size_t index = 0; index < sizeof(std::uint32_t); ++index) {
            damaged[offset + index] = std::byte{0xFF};
        }

        EXPECT_TRUE(CodeStore(damaged).toBytes(kNoLimit).empty()) << offset;
    }
}

// An app that changes its programs leaves the old ones behind, which go once the store outgrows its limit.
TEST_F(CodeStoreTest, KeepsOnlyTheCodeOfThisRunOnceItOutgrowsTheLimit) {
    const std::vector<std::byte> kept = makeBytes();
    CodeStore store(kept);
    EXPECT_TRUE(store.find(makeKey("sky")));
    store.add(makeKey("water"), makeCode(9, 10));
    EXPECT_GT(store.toBytes(kNoLimit).size(), kept.size());

    CodeStore next(store.toBytes(kept.size()));
    EXPECT_FALSE(next.find(makeKey("plane")));
    EXPECT_EQ(next.find(makeKey("sky")), makeCode(5, 7));
    EXPECT_EQ(next.find(makeKey("water")), makeCode(9, 10));
}

} // namespace haylen::gpu
