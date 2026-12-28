#include <gtest/gtest.h>
#include <lua.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "content/BytecodeCompiler.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "support/LuaFixture.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::content {

class HpakPackageTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kMegabyte = 1024 * 1024;

    [[nodiscard]] static std::map<std::string, std::vector<std::uint8_t>> makeFiles() {
        std::map<std::string, std::vector<std::uint8_t>> files;
        const auto text = [&files](const std::string& path, const std::string& content) { files.emplace(path, test::TestFiles::bytes(content)); };
        text("haylen.json", R"({"name": "Release Test", "identifier": "com.haylen.app.tests", "plugins": {"ads": {}}})");
        text("source/main.lua", "local menu = require('scenes.menu')\nlocal assets = require('haylen.assets')\nloaded = menu.name .. ' ' .. assets.json('data/config.json').level .. ' ' .. assets.fileSize('world/terrain.bin')");
        text("source/scenes/menu.lua", "return {name = 'menu'}");
        text("plugins/ads/plugin.json", R"({"contract": 1, "id": "ads", "version": "1.0.0", "platforms": ["ios"]})");
        text("plugins/ads/source/init.lua", "return {}");
        text("content/data/config.json", R"({"level": 3})");
        text("content/empty.txt", "");
        files.emplace("content/world/terrain.bin", test::TestFiles::randomBytes(9 * kMegabyte, 1));
        return files;
    }

    void build(const std::map<std::string, std::vector<std::uint8_t>>& files) {
        release.build(haylen::io::MemoryPackage("source", files));
    }

    [[nodiscard]] std::shared_ptr<haylen::io::Package> open() const {
        return release.open();
    }

    test::ReleaseFixture release{std::make_shared<lua::content::BytecodeCompiler>()};
};

TEST_F(HpakPackageTest, RunsAnAppFromItsRelease) {
    build(makeFiles());
    const std::shared_ptr<haylen::io::Package> package = open();
    test::LuaFixture fixture({}, nullptr, {.wrapPackage = [&package](const std::shared_ptr<haylen::io::Package>&) { return package; }});
    fixture.frames(1);

    lua_State* L = fixture.lua();
    lua_getglobal(L, "loaded");
    EXPECT_STREQ(lua_tostring(L, -1), "menu 3 9437184");
    lua_pop(L, 1);
}

} // namespace haylen::lua::content
