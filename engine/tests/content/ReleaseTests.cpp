#include <gtest/gtest.h>

#include <memory>

#include "content/ReleasePackage.hpp"
#include "haylen/content/Error.hpp"
#include "support/EngineFixture.hpp"
#include "support/MarkingModuleCompiler.hpp"
#include "support/ReleaseFixture.hpp"

namespace haylen::content {

class ReleaseTest : public ::testing::Test {
  protected:
    test::ReleaseFixture release{std::make_shared<test::MarkingModuleCompiler>()};
    std::unique_ptr<test::EngineFixture> app;
};

TEST_F(ReleaseTest, RefusesBytecodeOfAnotherAbi) {
    release.build({{"haylen.json", R"({"name": "Release Lua", "identifier": "com.haylen.app.tests"})"}, {"source/main.lua", "loaded = true"}});
    Compatibility other = release.getCompatibility();
    other.moduleAbi = "lua-5.4-f0-i4-x4-l8-n8-le";
    const VerifyingKey trusted = release.getSigningKey().getVerifyingKey();
    try {
        static_cast<void>(ReleasePackage::open(release.getFiles(), release.getKeys(), std::span(&trusted, 1), other));
        FAIL() << "A release of another module ABI must not open.";
    } catch (const Error& error) {
        EXPECT_EQ(error.getCode(), Error::Code::ModuleBytecodeIncompatible) << error.what();
    }
}

} // namespace haylen::content
