#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::platform {

TEST(AccessibilityTest, ReadsTheSettingsAndHearsTheirChanges) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        accessibility = require('haylen.accessibility')
        events = require('haylen.events')
        heard = {}
        events.on('accessibilitySettingsChanged', function(settings) heard[#heard + 1] = settings.textScale .. ' ' .. tostring(settings.highContrast) end)
        describe = function()
            local settings = accessibility.settings()
            return table.concat({settings.textScale, tostring(settings.reducedMotion), tostring(settings.highContrast), tostring(settings.reducedTransparency), tostring(settings.screenReader), settings.doubleClickInterval, settings.doubleTapInterval, settings.longPressDuration}, ' ')
        end
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return describe()"), "1.0 false false false false 0.5 0.35 0.5");

    fixture.device().setAccessibilitySettings({.textScale = 2.0F, .reducedMotion = true, .highContrast = true, .reducedTransparency = true, .screenReader = true, .doubleClickInterval = 0.9F, .doubleTapInterval = 0.3F, .longPressDuration = 1.5F});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return describe()"), "2.0 true true true true 0.9 0.3 1.5");
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "2.0 true");
}

TEST(AccessibilityTest, ReadsTheColorsThatTheSystemForces) {
    test::LuaFixture fixture;
    fixture.runLua("accessibility = require('haylen.accessibility')");
    EXPECT_EQ(fixture.lua("return tostring(accessibility.settings().forcedColors)"), "false");

    haylen::platform::SystemColors colors;
    colors.set(haylen::platform::SystemColors::Role::Canvas, haylen::math::Color::fromRgba8(0, 0, 0));
    colors.set(haylen::platform::SystemColors::Role::CanvasText, haylen::math::Color::fromRgba8(255, 255, 0));
    colors.set(haylen::platform::SystemColors::Role::Highlight, haylen::math::Color::fromRgba8(26, 235, 255));
    fixture.device().setAccessibilitySettings({.highContrast = true, .forcedColors = colors});
    // clang-format off
    fixture.runLua(R"(
        events = require('haylen.events')
        events.on('accessibilitySettingsChanged', function(settings) heard = tostring(settings.highContrast) .. ' ' .. tostring(settings.forcedColors.canvasText) end)
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local forced = accessibility.settings().forcedColors return tostring(forced.canvas) .. ' ' .. tostring(forced.highlight) .. ' ' .. forced.canvasText.g"), "#FF000000 #FF1AEBFF 1.0");
    EXPECT_EQ(fixture.lua("return heard"), "true #FFFFFF00");
}

TEST(AccessibilityTest, ScalesTextByTheTextSizeOfTheSystem) {
    test::LuaFixture fixture;
    fixture.runLua("accessibility = require('haylen.accessibility')");
    EXPECT_EQ(fixture.lua("return accessibility.scaleText(17)"), "17.0");

    haylen::platform::TextCurve curve = haylen::platform::TextCurve::uniform(1.5F);
    for (std::size_t sample = 0; sample < haylen::platform::TextCurve::kSampleSizes.size(); ++sample) {
        curve.setSize(haylen::platform::TextCurve::Family::Display, sample, haylen::platform::TextCurve::kSampleSizes[sample] * 1.25F);
    }

    fixture.device().setAccessibilitySettings({.textScale = curve.getFactor(), .textCurve = curve});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return accessibility.scaleText(17) .. ' ' .. accessibility.scaleText(17, 'body') .. ' ' .. accessibility.scaleText(40, 'display') .. ' ' .. accessibility.settings().textScale"), "25.5 25.5 50.0 1.5");
    EXPECT_NE(fixture.lua("return accessibility.scaleText(-1)").find("The text size is not a number of points that is 0 or larger."), std::string::npos);
    EXPECT_NE(fixture.lua("return accessibility.scaleText(12, 'huge')").find("huge"), std::string::npos);
}

TEST(AccessibilityTest, ShortensAndSkipsTheMotionThatOptsIn) {
    test::LuaFixture fixture;
    fixture.device().setAccessibilitySettings({.reducedMotion = true});
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        tween = require('haylen.tween')
        scene = require('haylen.scene')
        panel = {x = 0, y = 0}
        tween.to(panel, 1, {x = 100}, {reducedMotion = 'skip'})
        tween.to(panel, 1, {y = 100}, {reducedMotion = 'shorten'})
        scene.push({enter = function() entered = true end}, {duration = 2, effect = 'fade', reducedMotion = 'skip'})
    )");
    // clang-format on
    fixture.frames(1, 0.125);
    EXPECT_EQ(fixture.lua("return panel.x .. ' ' .. panel.y .. ' ' .. tostring(entered)"), "100.0 50.0 true");
    EXPECT_NE(fixture.lua("tween.to(panel, 1, {x = 0}, {reducedMotion = 'slow'})").find("slow"), std::string::npos);
}

// A script reads the live setting and the text of an element as a screen reader moves through it, and selects or replaces that text the way a screen reader does.
TEST(AccessibilityTest, ReadsTheTextOfAnElementAndSelectsOrReplacesIt) {
    test::LuaFixture fixture;
    using Element = haylen::platform::AccessibilityElement;
    const std::vector<Element> tree{{.id = 4, .role = Element::Role::TextField, .label = "Name", .value = "Ana Lu", .actions = static_cast<std::uint8_t>(Element::SetSelection | Element::ReplaceText), .live = Element::Live::Polite, .text = {.graphemes = {1, 1, 1, 1, 1, 1}, .wordStarts = {0, 4}, .lineStarts = {0}, .selectionStart = 2, .selectionEnd = 2}}};
    fixture.engine().getAccessibility().publish(tree, 4);
    // clang-format off
    fixture.runLua(R"(
        accessibility = require('haylen.accessibility')
        local field = accessibility.elements()[1]
        described = table.concat({field.live, field.text.characters, table.concat(field.text.wordStarts, ' '), field.text.selectionStart, field.text.selectionEnd, table.concat(field.actions, ' ')}, ', ')
        accessibility.perform(4, 'setSelection', {selectionStart = 4, selectionEnd = 6})
        accessibility.perform(4, 'replaceText', {selectionStart = 0, selectionEnd = 3, text = 'Eva'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return described"), "polite, 6, 0 4, 2, 2, setSelection replaceText");

    std::vector<haylen::platform::Accessibility::Request> requests;
    fixture.engine().getAccessibility().takeRequests(requests);
    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[0].action, Element::SetSelection);
    EXPECT_EQ(requests[0].selectionStart, 4U);
    EXPECT_EQ(requests[0].selectionEnd, 6U);
    EXPECT_EQ(requests[1].action, Element::ReplaceText);
    EXPECT_EQ(requests[1].selectionEnd, 3U);
    EXPECT_EQ(requests[1].text, "Eva");
    EXPECT_NE(fixture.lua("accessibility.perform(4, 'setSelection', {selectionStart = 3, selectionEnd = 1})").find("The selection of an accessibility action starts after it ends."), std::string::npos);
    EXPECT_NE(fixture.lua("accessibility.perform(4, 'setSelection', {caret = 1})").find("Unknown option \"caret\"."), std::string::npos);
}

// The mirror of the outputs starts as `haylen.json` says, the app turns it on and off, and its groups take the text of the app for their key in the current language.
TEST(AccessibilityTest, TurnsTheMirrorOfTheOutputsOnAndOffAndLabelsItInTheLanguageOfTheApp) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Mirror", "accessibility": {"outputMirror": false}})"}});
    fixture.runLua("accessibility = require('haylen.accessibility')");
    EXPECT_EQ(fixture.lua("return tostring(accessibility.outputMirrorEnabled())"), "false");

    fixture.runLua("accessibility.setOutputMirrorEnabled(true)");
    EXPECT_EQ(fixture.lua("return tostring(accessibility.outputMirrorEnabled())"), "true");
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getAccessibility().getOutputMirrorLabel(), haylen::platform::Accessibility::kOutputMirrorLabel);

    // clang-format off
    fixture.runLua(R"(
        localization = require('haylen.localization')
        localization.addTexts('pt-BR', {haylen = {ui = {outputMirror = 'Na tela externa'}}})
        localization.setLanguage('pt-BR')
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getAccessibility().getOutputMirrorLabel(), "Na tela externa");
}

} // namespace haylen::lua::platform
