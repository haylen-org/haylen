#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "runtime/Process.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::platform {

TEST(SystemTest, ReportsTheInfoThemeAndBattery) {
    test::LuaFixture fixture;
    fixture.runLua("system = require('haylen.system')");
    EXPECT_EQ(fixture.lua("local info = system.info() return info.deviceKind .. ' ' .. tostring(info.cpuCores > 0) .. ' ' .. tostring(info.gpuName) .. ' ' .. #system.languages()"), "desktop true nil 0");
    EXPECT_EQ(fixture.lua("return system.theme()"), "light");
    EXPECT_EQ(fixture.lua("local battery = system.battery() return tostring(battery.level) .. ' ' .. tostring(battery.charging) .. ' ' .. battery.state"), "nil false unknown");

    fixture.device().setSystemInfo({.os = haylen::platform::SystemInfo::Os::Android, .osVersion = "16", .deviceModel = "Phone 9", .manufacturer = "Maker", .deviceKind = haylen::platform::SystemInfo::DeviceKind::Phone, .cpuName = "Chip G4", .cpuCores = 8, .memoryBytes = 12884901888, .scrollFriction = 0.125F});
    fixture.restart();
    // clang-format off
    fixture.runLua(R"(
        system = require('haylen.system')
        events = require('haylen.events')
        heard = {}
        events.on('systemThemeChanged', function(data) heard[#heard + 1] = data.theme end)
        events.on('batteryChanged', function(data) heard[#heard + 1] = data.state .. ' ' .. tostring(data.level) end)
        events.on('systemLanguagesChanged', function(data) heard[#heard + 1] = table.concat(data.languages, ',') end)
        local info = system.info()
        summary = table.concat({info.os, info.osVersion, info.deviceModel, info.manufacturer, info.deviceKind, info.cpuName, info.cpuCores, info.architecture, info.bits, info.memoryBytes, info.scrollFriction}, '|')
    )");
    // clang-format on
    // The architecture and the width of pointers are those of the build that runs, which no platform reports.
    const std::string architecture(haylen::platform::SystemInfo::architectureName(haylen::platform::SystemInfo::processArchitecture()));
    const std::string bits = std::to_string(sizeof(void*) * 8);
    EXPECT_EQ(fixture.lua("return summary"), "android|16|Phone 9|Maker|phone|Chip G4|8|" + architecture + "|" + bits + "|12884901888|0.125");

    fixture.device().setTheme(haylen::platform::Theme::Dark);
    fixture.device().setBattery({.level = 0.5F, .charging = true, .state = haylen::platform::Battery::State::Charging});
    fixture.device().setLanguages(std::vector<std::string>{"pt-BR", "en"});
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "dark, charging 0.5, pt-BR,en");
    EXPECT_EQ(fixture.lua("return table.concat(system.languages(), ',')"), "pt-BR,en");

    // The power saving mode and the time zone stay nil until the platform tells them.
    EXPECT_EQ(fixture.lua("return tostring(system.powerSaving()) .. ' ' .. tostring(system.timeZone())"), "nil nil");
    fixture.runLua("events.on('powerSavingChanged', function(data) heard[#heard + 1] = 'saving ' .. tostring(data.enabled) end) events.on('timeZoneChanged', function(data) heard[#heard + 1] = data.timeZone end)");
    fixture.device().setPowerSaving(true);
    fixture.device().setTimeZone("Asia/Tokyo");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return table.concat(heard, ', ')"), "dark, charging 0.5, pt-BR,en, saving true, Asia/Tokyo");
    EXPECT_EQ(fixture.lua("return tostring(system.powerSaving()) .. ' ' .. system.timeZone()"), "true Asia/Tokyo");
    EXPECT_EQ(fixture.lua("local battery = system.battery() return system.theme() .. ' ' .. battery.level .. ' ' .. tostring(battery.charging) .. ' ' .. battery.state"), "dark 0.5 true charging");

    // The thermal state reads unknown until the platform tells it, and every change reaches the app.
    EXPECT_EQ(fixture.lua("return system.thermalState()"), "unknown");
    fixture.runLua("events.on('thermalStateChanged', function(data) heard[#heard + 1] = 'thermal ' .. data.state end)");
    fixture.device().setThermalState(haylen::platform::ThermalState::Serious);
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return system.thermalState() .. ' ' .. heard[#heard]"), "serious thermal serious");
}

TEST(SystemTest, WritesAndReadsTheClipboardOrSaysWhyNot) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        system = require('haylen.system')
        async = require('async')
        answers = {}
        function remember(promise)
            async.spawn(function()
                local text, message, failure = promise:await()
                answers[#answers + 1] = failure and (failure.code .. ': ' .. message) or tostring(text)
            end)
        end
    )");
    // clang-format on
    fixture.runLua("remember(system.writeClipboardAsync('Island seed: 184467')) remember(system.readClipboardAsync())");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "2"; }));
    fixture.device().setClipboardAnswer({.state = haylen::platform::SystemAnswer::State::Denied, .message = "The person has not allowed the app to read the clipboard."});
    fixture.runLua("remember(system.writeClipboardAsync('Refused')) remember(system.readClipboardAsync()) system.writeClipboardAsync('Unheard')");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #answers") == "4"; }));
    EXPECT_EQ(fixture.lua("return answers[1] .. ' | ' .. answers[2]"), "nil | Island seed: 184467");
    EXPECT_EQ(fixture.lua("return answers[4]"), "denied: The person has not allowed the app to read the clipboard.");

    // A refusal that nothing awaits never stops the app.
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("system.writeClipboardAsync()").find("string expected"), std::string::npos);
}

// A clipboard call that its owner or its cancellation gives up rejects as cancelled, while a write still reaches the clipboard.
TEST(SystemTest, TheOwnerOrTheCancellationGivesUpAClipboardCall) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        system, async, haylen = require('haylen.system'), require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('written', system.writeClipboardAsync('Island seed: 184467', {owner = owner}))
        watch('read', system.readClipboardAsync({cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failures.written ~= nil and failures.read ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return failures.written"), "cancelled The call \"system.writeClipboardAsync\" was cancelled.");
    EXPECT_EQ(fixture.lua("return failures.read"), "cancelled The call \"system.readClipboardAsync\" was cancelled.");
    fixture.runLua("async.spawn(function() pasted = system.readClipboardAsync():await() end)");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return pasted ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return pasted"), "Island seed: 184467");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("system.readClipboardAsync({timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

// The licenses come from the folder of notices of the product, in the order of its index, and one missing text fails the whole read with a sentence that names its file.
TEST(SystemTest, ReadsTheLicensesOfWhatTheAppShips) {
    test::LuaFixture fixture;
    const test::TemporaryDirectory folder;
    folder.write("haylen-licenses.json", R"([{"name": "Haylen", "license": "MIT", "file": "haylen/haylen.txt"}, {"name": "Buoy Kit", "license": "Zlib", "file": "ocean-kit/notice.txt"}])");
    folder.write("haylen/haylen.txt", "Free forever.");
    folder.write("ocean-kit/notice.txt", "Buoys by the kit.");
    haylen::platform::Process::getCurrent().setNoticesFolder(folder.getPath());
    // clang-format off
    fixture.runLua(R"(
        system, async = require('haylen.system'), require('async')
        function read()
            answer = nil
            async.spawn(function()
                local licenses, message, failure = system.licensesAsync():await()
                if failure then
                    answer = failure.code .. ': ' .. message
                    return
                end

                local lines = {}
                for index, entry in ipairs(licenses) do
                    lines[index] = entry.name .. ' (' .. entry.license .. '): ' .. entry.text
                end
                answer = table.concat(lines, ' | ')
            end)
        end
        read()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return answer ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return answer"), "Haylen (MIT): Free forever. | Buoy Kit (Zlib): Buoys by the kit.");

    ASSERT_TRUE(std::filesystem::remove(folder.getPath() / "ocean-kit" / "notice.txt"));
    fixture.runLua("read()");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return answer ~= nil") == "true"; }));
    const std::string failure = fixture.lua("return answer");
    EXPECT_TRUE(failure.starts_with("failed: ")) << failure;
    EXPECT_NE(failure.find("ocean-kit/notice.txt"), std::string::npos) << failure;
}

} // namespace haylen::lua::platform
