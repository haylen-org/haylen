#include "storage/FileLocks.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <mutex>
#include <shared_mutex>

namespace haylen::storage {

TEST(FileLocksTest, HoldsUpOnlyTheStepsOfTheSameFile) {
    FileLocks locks;
    const std::shared_ptr<std::shared_mutex> film = locks.get("saves/film.bin");
    const std::shared_lock reading(*film);

    // The read of the film holds its own file against a write, by any case of its name, and no other one.
    const std::shared_ptr<std::shared_mutex> renamed = locks.get("saves/Film.bin");
    EXPECT_FALSE(std::unique_lock(*renamed, std::try_to_lock).owns_lock());
    const std::shared_ptr<std::shared_mutex> slot = locks.get("saves/slot.json");
    EXPECT_TRUE(std::unique_lock(*slot, std::try_to_lock).owns_lock());
}

} // namespace haylen::storage
