#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"

namespace haylen::lua::text {

class DocumentTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.runLua("text = require('haylen.text')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(DocumentTest, ReadsDocumentsAndSearchesThem) {
    fixture.runLua("doc = text.newDocument('first line\\nSecond Line\\n€uro')");
    EXPECT_EQ(lua("return doc.size .. ' ' .. doc.lineCount .. ' ' .. doc:line(2) .. ' ' .. doc:lineStart(3) .. ' ' .. doc:lineEnd(1) .. ' ' .. doc:lineOf(11)"), "29 3 Second Line 23 10 2");
    EXPECT_EQ(lua("return doc:count('codePoint') .. ' ' .. doc:convert(29, 'byte', 'utf16') .. ' ' .. doc:text(0, 5)"), "27 27 first");
    EXPECT_EQ(lua("local edited = doc:replace(0, 5, 'last') return edited:line(1) .. ' ' .. doc:line(1)"), "last line first line");
    EXPECT_EQ(lua("local match = doc:find('LINE') return match.from .. ' ' .. match.to"), "6 10");
    EXPECT_EQ(lua("return doc:find('line', {from = 7, matchCase = true}).from"), "6");
    EXPECT_EQ(lua("return #doc:findAll('line') .. ' ' .. #doc:findAll('line', {matchCase = true, limit = 1}) .. ' ' .. tostring(doc:find('zzz'))"), "2 1 nil");
    EXPECT_EQ(lua("local match = doc:find('(\\\\w+) (\\\\w+)', {regex = true, from = 11}) return doc:expand('(\\\\w+) (\\\\w+)', match.from, match.to, '$2 $1', {regex = true})"), "Line Second");
    EXPECT_NE(lua("return doc:findAll('[', {regex = true})").find("The search \"[\" is not a valid regular expression."), std::string::npos);
    EXPECT_EQ(lua("local s = doc:rectangle(1, 2, 2, 4) return #s.ranges .. ' ' .. s.main .. ' ' .. s.ranges[2].anchor .. ' ' .. s.ranges[2].head .. ' ' .. doc:column(13)"), "2 2 12 14 3");
    EXPECT_EQ(lua("local h = doc:compareLines(text.newDocument('first line\\nchanged\\n€uro\\nmore'))[1] return #doc:compareLines(doc) .. ' ' .. h.beforeFirst .. ' ' .. h.beforeCount .. ' ' .. h.afterFirst .. ' ' .. h.afterCount"), "0 2 1 2 1");
    EXPECT_NE(lua("return doc:line(4)").find("Line 4 lies outside the 3 lines of the text. Lines count from 1."), std::string::npos);
    EXPECT_NE(lua("return doc:find('x', {forward = true})").find("Unknown option \"forward\""), std::string::npos);
    EXPECT_NE(lua("return text.newDocument('\\xff')").find("valid UTF-8"), std::string::npos);
}

// Every edit, undo and redo reaches the listeners with its changes, its kind, what made it and the document before it.
TEST_F(DocumentTest, EditsBuffersAndTellsListeners) {
    fixture.runLua("buffer = text.newBuffer('hello', {pause = 1}) heard = {} owner = {} connection = buffer:on('change', function(event) heard[#heard + 1] = event.source .. ':' .. event.kind .. ':' .. event.before:text() .. ':' .. #event.changes after = event.after:text() end, {owner = owner})");
    fixture.runLua("buffer.selection = 5 buffer:apply({changes = {{from = 5, text = ' you'}}, kind = 'typing', time = 1}) buffer:apply({changes = {{from = 9, text = '!'}}, kind = 'typing', time = 1.5})");
    EXPECT_EQ(lua("local s = buffer.selection return buffer.text .. ' ' .. s.ranges[1].head .. ' ' .. tostring(buffer.canUndo)"), "hello you! 10 true");
    EXPECT_EQ(lua("return tostring(buffer:undo()) .. ' ' .. buffer.text .. ' ' .. buffer.selection.ranges[1].head .. ' ' .. tostring(buffer:undo())"), "true hello 5 false");
    EXPECT_EQ(lua("buffer:redo() buffer:markSaved() local saved = buffer.saved buffer:replace(0, 1, 'J') return tostring(saved) .. ' ' .. tostring(buffer.saved) .. ' ' .. buffer.text"), "true false Jello you!");
    EXPECT_EQ(lua("buffer:beginGroup() buffer:replace(0, 0, 'a') buffer:replace(0, 0, 'b') buffer:endGroup() buffer:undo() return buffer.text"), "Jello you!");
    EXPECT_EQ(lua("return table.concat(heard, ',')"), "edit:typing:hello:1,edit:typing:hello you:1,undo:command:hello you!:1,redo:command:hello:1,edit:command:hello you!:1,edit:command:Jello you!:1,edit:command:aJello you!:1,undo:command:baJello you!:1");
    EXPECT_EQ(lua("return after"), "Jello you!");
    EXPECT_EQ(lua("connection:disconnect() buffer:reset('new') return #heard .. ' ' .. buffer.text .. ' ' .. tostring(buffer.canUndo)"), "8 new false");
    EXPECT_EQ(lua("local before = buffer.revision buffer:apply({changes = {}, kind = 'format'}) local formatted = buffer.revision buffer:undo() return tostring(buffer.revision == before) .. ' ' .. tostring(buffer:hasRevision(formatted)) .. ' ' .. buffer.text"), "true true new");
    EXPECT_EQ(lua("buffer:apply({changes = {{from = 3, text = '?'}}, kind = 'typing', time = 5}) buffer:breakGroup() buffer:apply({changes = {{from = 4, text = '?'}}, kind = 'typing', time = 5.1}) buffer:undo() local once = buffer.text buffer:undo() return once .. ' ' .. buffer.text"), "new? new");
    EXPECT_EQ(lua("buffer:reset('') for index, letter in ipairs({'o', 'i'}) do buffer:beginComposition() buffer:apply({changes = {{from = index - 1, text = letter}}, selection = {ranges = {{anchor = 0}}}, kind = 'typing', time = 9 + index / 10}) buffer:completeSelection({ranges = {{anchor = index}}}) buffer:endComposition() end buffer:undo() local undone = buffer.text buffer:redo() return '[' .. undone .. '] ' .. buffer.text .. ' ' .. buffer.selection.ranges[1].head"), "[] oi 2");
    EXPECT_NE(lua("buffer:endComposition()").find("The \"endComposition\" call has no matching \"beginComposition\"."), std::string::npos);
    EXPECT_NE(lua("buffer:apply({changes = {{from = 2, to = 1, text = ''}}})").find("error"), std::string::npos);
    EXPECT_NE(lua("buffer:apply({changes = {{from = 0}}, selection = {ranges = {{anchor = 9}}}})").find("The selection after an edit must lie inside the edited text"), std::string::npos);
    EXPECT_NE(lua("buffer:on('edit', function() end)").find("The text buffer has no event \"edit\". Its only event is \"change\"."), std::string::npos);
    EXPECT_NE(lua("buffer:apply({changes = {}, kind = 'typed'})").find("error"), std::string::npos);
}

TEST_F(DocumentTest, HighlightsBuffersAsTheyChange) {
    fixture.runLua("buffer = text.newBuffer('local a = 1\\nreturn a') highlighter = text.newHighlighter('lua', buffer)");
    EXPECT_EQ(lua("local done = highlighter:update(1) local t = highlighter:tokens(1)[1] return tostring(done) .. ' ' .. highlighter.name .. ' ' .. t.from .. ' ' .. t.to .. ' ' .. t.token"), "true lua 0 5 keyword");
    EXPECT_EQ(lua("buffer:replace(0, 0, '--[[\\n') return tostring(highlighter.done) .. ' ' .. tostring(highlighter:update(1)) .. ' ' .. highlighter:tokens(3)[1].token"), "false true comment");
    EXPECT_EQ(lua("return tostring(highlighter:regionOpen(1)) .. ' ' .. tostring(highlighter:regionOpen(3))"), "true true");
    fixture.runLua("custom = text.newHighlighter({name = 'tiny', keywords = {keyword = {'go'}}, numbers = 'number'}, text.newBuffer('go 42')) custom:update(1)");
    EXPECT_EQ(lua("local t = custom:tokens(1) return #t .. ' ' .. t[2].token .. ' ' .. table.concat(custom.tokenNames, ',')"), "2 number keyword,number");
    EXPECT_NE(lua("text.newHighlighter('cobol', buffer)").find("There are no built-in highlight rules named \"cobol\""), std::string::npos);
    EXPECT_NE(lua("text.newHighlighter({name = 'x', colors = {}}, buffer)").find("Unknown key \"colors\" in the table of highlight rules."), std::string::npos);
}

TEST_F(DocumentTest, KeepsRangesAndLineHeights) {
    fixture.runLua("buffer = text.newBuffer('abcdef') marks = text.newRangeSet() marks:add(2, 4, 7) marks:add(5, 5) buffer:on('change', function(event) marks:map(event) end)");
    EXPECT_EQ(lua("buffer:replace(0, 0, 'xx') local found = marks:find(0, 10) return marks.size .. ' ' .. found[1].from .. ' ' .. found[1].to .. ' ' .. found[1].value .. ' ' .. found[2].from"), "2 4 6 7 7");
    EXPECT_EQ(lua("buffer:replace(3, 7, '') return marks.size .. ' ' .. #marks:starting(0, 10)"), "1 1");
    EXPECT_EQ(lua("marks:replace(0, 10, {{from = 1, to = 2, value = 3}}) return marks:starting(0, 10)[1].value"), "3");

    fixture.runLua("heights = text.newLineHeights(20, 10) heights:set(2, 50)");
    EXPECT_EQ(lua("return heights.count .. ' ' .. heights.total .. ' ' .. heights:top(3) .. ' ' .. heights:lineAt(75) .. ' ' .. tostring(heights:measured(2))"), "10 230.0 70.0 3 true");
    EXPECT_EQ(lua("heights:splice(11, 0, 2) heights.estimate = 10 return heights.count .. ' ' .. heights.total .. ' ' .. heights:get(12)"), "12 160.0 10.0");
    EXPECT_NE(lua("heights:get(0)").find("Line 0 lies outside the lines from 1 to 12 of the view."), std::string::npos);
}

} // namespace haylen::lua::text
