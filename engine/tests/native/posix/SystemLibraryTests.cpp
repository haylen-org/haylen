#include "haylen/native/posix/SystemLibrary.hpp"

#include "support/TestPaths.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace haylen::native {

class SystemLibraryTest : public testing::Test {
  protected:
    static constexpr const char* kAbsent = "libhaylen-absent.so.1";

    std::int32_t (*add)(std::int32_t, std::int32_t) = nullptr;
    void (*absent)() = nullptr;
    const std::string path = test::TestPaths::getNativeTestLibrary().string();
};

TEST_F(SystemLibraryTest, TheFirstLibraryThatTheSystemHoldsGivesItsFunctions) {
    SystemLibrary library(kAbsent, {path.c_str()});
    library.find(add, "native_test_add");
    ASSERT_NE(add, nullptr);
    EXPECT_EQ(add(2, 3), 5);
    EXPECT_TRUE(library.isComplete());
    EXPECT_NE(library.getFailure().find(kAbsent), std::string::npos);
}

TEST_F(SystemLibraryTest, ASystemWithoutTheLibraryNamesItAndGivesNoFunction) {
    SystemLibrary library(kAbsent, {"libhaylen-absent.so.0"});
    library.find(add, "native_test_add");
    EXPECT_EQ(add, nullptr);
    EXPECT_FALSE(library.isComplete());
    EXPECT_EQ(library.getMissing(), std::vector<std::string>{kAbsent});
    EXPECT_NE(library.getFailure().find("libhaylen-absent.so.0"), std::string::npos);
}

TEST_F(SystemLibraryTest, ALibraryThatLacksAFunctionNamesTheFunction) {
    SystemLibrary library(path.c_str());
    library.find(add, "native_test_add");
    library.find(absent, "native_test_absent");
    EXPECT_NE(add, nullptr);
    EXPECT_EQ(absent, nullptr);
    EXPECT_FALSE(library.isComplete());
    EXPECT_EQ(library.getMissing(), std::vector<std::string>{"native_test_absent"});
}

} // namespace haylen::native
