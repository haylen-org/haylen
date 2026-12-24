#include <gtest/gtest.h>

#include <map>
#include <string>

#include "NotesPlugin.h"
#include "TilesPlugin.h"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::assets {

// Scripts load the assets of a type that a plugin adds through the contract like the assets of the engine, such as the notes of a plugin of C, whose value is the object of the type registry that the plugin made of the file.
class PluginAssetsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("assets = require('haylen.assets') async = require('async')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture{{{"content/art/tile.tile", "3 2"}, {"content/notes/two.note", "a\nb\n"}}, nullptr, {.appPlugins = {{.id = "c-notes", .entry = &haylen_plugin_c_notes}, {.id = "c-tiles", .entry = &haylen_plugin_c_tiles}}}};
};

TEST_F(PluginAssetsTest, LoadsAndReloadsTheAssetsOfATypeOfAPlugin) {
    lua("note = assets.load('notes/two.note')");
    EXPECT_EQ(lua("return note.type .. ' ' .. note.path .. ' ' .. note.value.lines"), "c-notes.note notes/two.note 2");
    EXPECT_EQ(lua("return tostring(assets.load('notes/two.note', 'c-notes.note') == note) .. ' ' .. tostring(assets.hasType('c-notes.note'))"), "true true");

    lua("async.spawn(function() later = assets.loadAsync('notes/two.note'):await() end)");
    ASSERT_TRUE(fixture.frameUntil([&] { return lua("return later ~= nil") == "true"; }));
    EXPECT_EQ(lua("return tostring(later == note)"), "true");

    fixture.package().setFile("content/notes/two.note", test::TestFiles::bytes("a\nb\nc\n"));
    EXPECT_EQ(lua("local reloaded = assets.reload('notes/two.note') return reloaded.inPlace .. ' ' .. note.value.lines"), "1 3");
}

// A type of a plugin whose value is a texture of the engine reaches scripts as the texture, also under the name of the type of the engine.
TEST_F(PluginAssetsTest, ATextureOfAPluginIsATextureOfScripts) {
    EXPECT_EQ(lua("local tile = assets.load('art/tile.tile') return tile.width .. ' ' .. tile.height .. ' ' .. tostring(tile == assets.load('art/tile.tile', 'texture'))"), "3 2 true");
}

} // namespace haylen::lua::assets
