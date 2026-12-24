#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

#include "io/Address.hpp"

namespace haylen::io {

// What an address keeps secret, such as the token of a signed download, never reaches the sentences that people read.
TEST(AddressTest, LeavesOutTheUserTheQueryAndTheFragment) {
    const std::vector<std::pair<std::string, std::string>> cases{
        {"https://example.com/apps/garden.zip?token=secret", "https://example.com/apps/garden.zip"}, {"https://example.com/apps/garden.zip#secret", "https://example.com/apps/garden.zip"}, {"https://example.com?token=secret", "https://example.com"}, {"https://maker:secret@example.com:8443/garden.zip", "https://example.com:8443/garden.zip"}, {"https://maker@home:secret@example.com/@team/garden.zip", "https://example.com/@team/garden.zip"}, {"https://example.com/@team/garden.zip", "https://example.com/@team/garden.zip"}, {"/apps/what?/garden#2.zip", "/apps/what?/garden#2.zip"},
    };
    for (const auto& [address, shown] : cases) {
        EXPECT_EQ(Address::describe(address), shown);
    }
}

} // namespace haylen::io
