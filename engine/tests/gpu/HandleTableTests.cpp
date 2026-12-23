#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/HandleTable.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

// A slot that is taken again and again, as the render target of every frame takes the slot its predecessor left, keeps every earlier id away from its record, well past the 4096 reuses after which a generation of 12 bits wrapped.
TEST(HandleTableTest, KeepsTheIdsOfDestroyedRecordsAwayFromTheirSlotPastManyReuses) {
    HandleTable<std::string> table("image");
    const std::uint64_t first = table.add("first");
    static_cast<void>(table.remove(first));

    std::uint64_t latest = 0;
    for (int reuse = 0; reuse < 5000; ++reuse) {
        latest = table.add("next");
        ASSERT_EQ(table.find(first), nullptr);
        static_cast<void>(table.remove(latest));
    }

    latest = table.add("last");
    EXPECT_EQ(table.capacity(), 1);
    EXPECT_EQ(table.find(first), nullptr);
    ASSERT_NE(table.find(latest), nullptr);
    EXPECT_EQ(*table.find(latest), "last");
}

TEST(HandleTableTest, NamesNoRecordWithIdZeroOrAnIdItNeverGave) {
    HandleTable<int> table("buffer");
    const std::uint64_t id = table.add(7);

    EXPECT_NE(id, 0U);
    EXPECT_EQ(table.find(0), nullptr);
    EXPECT_EQ(table.find(id + 1), nullptr);
    EXPECT_FALSE(table.remove(0).has_value());

    try {
        static_cast<void>(table.get(id + 1));
        FAIL() << "A missing record was found.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getRule(), ContractError::Rule::MissingObject);
        EXPECT_STREQ(error.what(), "Haylen hit an internal error in its graphics device. Report it with the steps that led to it.");
    }
}

// The device clears its tables when it shuts down, and an id from before never names a record made after.
TEST(HandleTableTest, KeepsTheGenerationsOfItsSlotsThroughAClear) {
    HandleTable<int> table("sampler");
    const std::uint64_t before = table.add(1);
    table.clear();

    EXPECT_EQ(table.size(), 0);
    const std::uint64_t after = table.add(2);
    EXPECT_NE(after, before);
    EXPECT_EQ(table.find(before), nullptr);
    ASSERT_NE(table.find(after), nullptr);
    EXPECT_EQ(*table.find(after), 2);
}

// The table of a device that replaces a lost one holds the live records of that device under their ids, whatever order they come in, and neither a new record nor a slot that is taken again answers to an id that the lost device gave.
TEST(HandleTableTest, KeepsTheIdsOfTheRecordsOfALostDevice) {
    HandleTable<int> lost("image");
    std::vector<std::uint64_t> ids;
    for (int record = 0; record < 6; ++record) {
        ids.push_back(lost.add(int{record}));
    }

    const std::uint64_t destroyed = ids[1];
    static_cast<void>(lost.remove(destroyed));
    static_cast<void>(lost.remove(ids[4]));
    ids[4] = lost.add(40);

    HandleTable<int> table("image");
    table.continueAfter(1, 0);
    EXPECT_EQ(table.add(5, ids[5]), ids[5]);
    EXPECT_EQ(table.add(40, ids[4]), ids[4]);
    EXPECT_EQ(table.add(0, ids[0]), ids[0]);
    EXPECT_THROW(static_cast<void>(table.add(9, ids[4])), ContractError);
    EXPECT_EQ(*table.find(ids[4]), 40);

    std::vector<std::uint64_t> added;
    for (int record = 0; record < 8; ++record) {
        added.push_back(table.add(100 + record));
    }

    EXPECT_EQ(table.size(), 11);
    EXPECT_EQ(table.find(destroyed), nullptr);
    EXPECT_EQ(*table.find(ids[0]), 0);
    EXPECT_EQ(*table.find(ids[5]), 5);
    for (std::size_t index = 0; index < added.size(); ++index) {
        EXPECT_EQ(lost.find(added[index]), nullptr);
        EXPECT_EQ(*table.find(added[index]), 100 + static_cast<int>(index));
    }

    static_cast<void>(table.remove(ids[5]));
    static_cast<void>(table.add(7));
    EXPECT_EQ(table.find(ids[5]), nullptr);
}

} // namespace haylen::gpu
