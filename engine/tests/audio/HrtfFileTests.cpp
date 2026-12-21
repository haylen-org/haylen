#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include "audio/HrtfFile.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/ByteWriter.hpp"

namespace haylen::audio {

// The `.hrtf` files of the responses of the ears of a head, which the reader takes whole or refuses as damaged.
class HrtfFileTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kRate = 48000;
    static constexpr std::size_t kLength = 8;

    // Writes a file of directions on the horizon every 90 degrees, each with an impulse in both ears two samples after the index of the direction, so the delay of its ears is its index.
    [[nodiscard]] static std::vector<std::uint8_t> write(std::uint32_t count, float sample = 1.0F) {
        core::ByteWriter writer;
        writer.writeInteger(HrtfFile::kMagic);
        writer.writeInteger(HrtfFile::kVersion);
        writer.writeInteger(kRate);
        writer.writeInteger(static_cast<std::uint32_t>(kLength));
        writer.writeInteger(count);
        for (std::uint32_t index = 0; index < count; ++index) {
            writer.writeFloat(static_cast<float>(index) * 1.5707964F);
            writer.writeFloat(0.0F);
            for (std::size_t ear = 0; ear < 2; ++ear) {
                for (std::size_t position = 0; position < kLength; ++position) {
                    writer.writeFloat(position == index + 2 ? sample : 0.0F);
                }
            }
        }

        const std::span<const std::byte> bytes = writer.getBytes();
        std::vector<std::uint8_t> file(bytes.size());
        for (std::size_t index = 0; index < bytes.size(); ++index) {
            file[index] = static_cast<std::uint8_t>(bytes[index]);
        }

        return file;
    }

    static void expectDamaged(const std::vector<std::uint8_t>& bytes) {
        try {
            static_cast<void>(HrtfFile::decode(bytes, "heads/kemar.hrtf"));
            ADD_FAILURE() << "The damaged file was read.";
        } catch (const content::Error& error) {
            EXPECT_STREQ(error.what(), "The file of a head \"heads/kemar.hrtf\" is damaged or was not made by this version of Haylen.");
        }
    }
};

TEST_F(HrtfFileTest, ReadsTheResponsesOfEveryDirection) {
    const HrtfSet set = HrtfFile::decode(write(4), "heads/kemar.hrtf");
    EXPECT_EQ(set.getSampleRate(), kRate);
    EXPECT_EQ(set.getResponseCount(), 4U);

    std::vector<float> left(set.getLength());
    std::vector<float> right(set.getLength());
    const HrtfSet::Delays delays = set.interpolate(1.5707964F, 0.0F, left, right);
    EXPECT_FLOAT_EQ(delays.left, 1.0F);
    EXPECT_FLOAT_EQ(delays.right, 1.0F);
}

TEST_F(HrtfFileTest, RefusesAFileThatIsDamaged) {
    std::vector<std::uint8_t> magic = write(2);
    magic[0] = 'X';
    expectDamaged(magic);

    std::vector<std::uint8_t> version = write(2);
    version[4] = 2;
    expectDamaged(version);

    std::vector<std::uint8_t> truncated = write(2);
    truncated.pop_back();
    expectDamaged(truncated);

    std::vector<std::uint8_t> longer = write(2);
    longer.push_back(0);
    expectDamaged(longer);

    // A count that claims more directions than the file holds fails before the reader allocates them.
    std::vector<std::uint8_t> count = write(2);
    count[16] = 0xFF;
    count[17] = 0xFF;
    expectDamaged(count);

    expectDamaged(write(0));
    expectDamaged(write(2, std::numeric_limits<float>::quiet_NaN()));
    expectDamaged({});
}

} // namespace haylen::audio
