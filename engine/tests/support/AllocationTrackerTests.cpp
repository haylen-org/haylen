#include <gtest/gtest.h>

#include <new>

#include "support/AllocationTracker.hpp"

namespace haylen::test {

// The test calls the allocation functions themselves, since an optimizing compiler may leave out the allocation of a new-expression whose storage nothing reads.
TEST(AllocationTrackerTest, CountsEveryFormOfAllocation) {
    const AllocationTracker tracker;
    void* single = ::operator new(sizeof(int));
    void* array = ::operator new[](64 * sizeof(int));
    void* quiet = ::operator new(sizeof(int), std::nothrow);
    void* quietArray = ::operator new[](128 * sizeof(int), std::nothrow);
    EXPECT_EQ(tracker.getLargest(), 128 * sizeof(int));
    EXPECT_EQ(tracker.getTotal(), (2 + 64 + 128) * sizeof(int));

    ::operator delete[](quietArray, std::nothrow);
    ::operator delete(quiet, std::nothrow);
    ::operator delete[](array);
    ::operator delete(single);
}

#if defined(__APPLE__)
// On Apple platforms the tracker finds the code of the GPU driver once for each image that dyld adds, since resolving the caller of every allocation searches the symbols of the large test program each time.
TEST(AllocationTrackerTest, ResolvesNoImageForAnAllocation) {
    const AllocationTracker warmUp;
    const std::size_t resolved = AllocationTracker::getResolvedImages();

    const AllocationTracker tracker;
    for (int index = 0; index < 1000; ++index) {
        void* block = ::operator new(sizeof(int));
        AllocationTracker::keep(block);
        ::operator delete(block);
    }
    EXPECT_EQ(tracker.getTotal(), 1000 * sizeof(int));
    EXPECT_EQ(AllocationTracker::getResolvedImages(), resolved);
}
#endif

} // namespace haylen::test
