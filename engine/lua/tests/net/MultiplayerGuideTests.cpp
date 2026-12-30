#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <string_view>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua::net {

// The code of the matches of `docs/network/multiplayer.md`, which people copy into their games, played by two players over a line that the test cuts and opens again.
class MultiplayerGuideTest : public ::testing::Test {
  protected:
    static constexpr std::array<std::string_view, 7> kModules{"match/arena", "match/match-time", "match/rollback-match", "match/desync-check", "match/replicated-match", "match/prediction-server", "match/prediction-client"};
    static constexpr std::array<std::string_view, 3> kModels{"prediction", "replicated", "rollback"};

    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            local net = require('haylen.net')
            local snapshots = require('haylen.snapshots')

            -- The peer of a player whose connection the test cuts and opens again. Meanwhile nothing arrives, and both sides hear what a server tells of a player that may come back.
            local Line = {cut = false, network = net.newLocalNetwork({latency = 0.03, jitter = 0.01})}
            function Line.addPeer(role)
                local peer, line = Line.network:addPeer(role), {news = {}, others = {}}
                function line:send(player, data, options)
                    assert(self.others[player], 'The peer sent a message to a player that is away.')
                    peer:send(player, data, options)
                end
                function line:receive()
                    local events = self.news
                    self.news = {}
                    for _, event in ipairs(peer:receive()) do
                        if event.kind == 'joined' then
                            self.others[event.player] = true
                        end
                        if event.kind ~= 'received' or not Line.cut then
                            events[#events + 1] = event
                        end
                    end
                    return events
                end
                function line:tell(kind, forGood)
                    for player in pairs(self.others) do
                        self.others[player] = kind == 'joined'
                        self.news[#self.news + 1] = {kind = kind, player = player, mayReturn = kind == 'left' and not forGood, returned = kind == 'joined'}
                    end
                end
                function line:close() peer:close() end
                return setmetatable(line, {__index = function(_, name) return peer[name] end})
            end

            -- Loads the rollback of the guide with snapshots of its own, since one app holds one match with rollback.
            function Line.loadRollback()
                local states = snapshots.newSnapshots()
                package.loaded['haylen.snapshots'] = setmetatable({}, {__index = function(_, name)
                    local method = name ~= 'setSimulating' and name ~= 'setResimulating' and states[name]
                    return method and function(...) return method(states, ...) end or snapshots[name]
                end})
                package.loaded['match.rollback-match'], package.loaded['match.desync-check'] = nil, nil
                local loaded = require('match.rollback-match')
                package.loaded['haylen.snapshots'] = snapshots
                return loaded
            end

            local Matches = {}
            function Matches.prediction(host, guest)
                return require('match.prediction-server').new(host), require('match.prediction-client').new(guest)
            end
            function Matches.replicated(host, guest)
                local ReplicatedMatch = require('match.replicated-match')
                return ReplicatedMatch.new(host, true), ReplicatedMatch.new(guest)
            end
            function Matches.rollback(host, guest)
                local first, second = Line.loadRollback(), Line.loadRollback()
                return first.new(host, {1, 2}), second.new(guest, {1, 2})
            end

            -- Plays a model for the seconds while the guest holds the buttons.
            local function play(seconds, buttons)
                for _ = 1, seconds * 60 do
                    Line.network:advance(1 / 60)
                    Line.host:update(1 / 60, 0)
                    Line.guest:update(1 / 60, buttons)
                end
            end

            -- Returns the place of the guest as a side of the match shows it.
            local function placeOf(match)
                for slot, player in pairs(match.players) do
                    if player.owner == 2 or slot == 2 or player.object then
                        return player.x
                    end
                end
            end

            -- Starts a match of the model whose players know each other.
            local function start(model)
                Line.network, Line.cut = net.newLocalNetwork({latency = 0.03, jitter = 0.01}), false
                local host, guest = Line.addPeer('server'), Line.addPeer('client')
                Line.network:advance(0)
                Line.network:advance(1)
                host:receive()
                guest:receive()
                if model ~= 'rollback' then
                    host:tell('joined')
                    guest:tell('joined')
                end

                Line.host, Line.guest = Matches[model](host, guest)
                play(3, 0)
                return host, guest
            end

            -- Cuts the connection of the guest and opens it again, and tells what each side did.
            function playGuide(model)
                local host, guest = start(model)
                local begin = placeOf(Line.host)
                play(1, 1)
                play(1, 0)
                local before = {placeOf(Line.host), placeOf(Line.guest)}
                Line.cut = true
                host:tell('left')
                guest:tell('left')
                play(5, 1)
                local during = placeOf(Line.host)
                local waited = Line.guest.waiting
                Line.cut = false
                host:tell('joined')
                guest:tell('joined')
                play(3, 0)
                local after = {placeOf(Line.host), placeOf(Line.guest)}
                play(1, 2)
                play(1, 0)
                local last = {placeOf(Line.host), placeOf(Line.guest)}
                Line.guest:update(0, 0)
                return string.format('moved %s, stood %s, waited %s, kept %s, went on %s, agree %s %s %s, ended %s', tostring(before[1] > begin), tostring(math.abs(during - before[1]) <= 60), tostring(waited), tostring(math.abs(after[1] - during) <= 60), tostring(last[1] < after[1]), tostring(before[1] == before[2]), tostring(after[1] == after[2]), tostring(last[1] == last[2]), tostring(Line.guest.ended or Line.host.ended or false))
            end

            -- Cuts the connection of the guest, which nobody takes back a second later, and tells what each side did then.
            function refuseGuide(model)
                local host, guest = start(model)
                Line.cut = true
                host:tell('left')
                guest:tell('left')
                play(1, 0)
                local waited = Line.guest.waiting and not Line.guest.ended
                host:tell('left', true)
                guest:tell('left', true)
                Line.host:update(1 / 60, 0)
                Line.guest:update(1 / 60, 0)
                return string.format('waited %s, ended %s, gone %s', tostring(waited), tostring(Line.guest.ended), tostring(Line.host.ended or placeOf(Line.host) == nil))
            end

            -- Cuts the connection of the guest for longer than the match waits, and tells what is left of it.
            function leaveGuide(model)
                local host, guest = start(model)
                Line.cut = true
                host:tell('left')
                guest:tell('left')
                play(62, 0)
                return string.format('gone %s', tostring(Line.host.ended or placeOf(Line.host) == nil))
            end
        )");
        // clang-format on
        ASSERT_EQ(fixture.engine().getError(), nullptr);
    }

    // The files of the app, each the first block of Lua after the sentence of the page that names it.
    [[nodiscard]] static std::map<std::string, std::string> readFiles() {
        std::ifstream file(test::TestPaths::getDocs() / "network" / "multiplayer.md");
        const std::string page{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        std::map<std::string, std::string> files{{"source/main.lua", ""}};
        for (const std::string_view module : kModules) {
            const std::string name = "source/" + std::string(module) + ".lua";
            constexpr std::string_view kStart = "\n```lua\n";
            const std::size_t start = page.find(kStart, page.find(name));
            const std::size_t end = page.find("\n```\n", start);
            if (start == std::string::npos || end == std::string::npos) {
                ADD_FAILURE() << "The guide holds no block of Lua for \"" << name << "\".";
                continue;
            }

            files.emplace(name, page.substr(start + kStart.size(), end + 1 - start - kStart.size()));
        }

        return files;
    }

    test::LuaFixture fixture{readFiles()};
};

// A phone that loses its network for some seconds comes back to its place in the match, which stood still meanwhile, and both players see the same afterwards.
TEST_F(MultiplayerGuideTest, GoesOnWithAPlayerThatComesBack) {
    for (const std::string_view model : kModels) {
        EXPECT_EQ(fixture.lua("return playGuide('" + std::string(model) + "')"), "moved true, stood true, waited true, kept true, went on true, agree true true true, ended false") << model;
    }
}

// A server that started again does not know the player, so the match ends for both as soon as they hear it, instead of standing still.
TEST_F(MultiplayerGuideTest, EndsAtOnceWhenNobodyTakesThePlayerBack) {
    for (const std::string_view model : kModels) {
        EXPECT_EQ(fixture.lua("return refuseGuide('" + std::string(model) + "')"), "waited true, ended true, gone true") << model;
    }
}

TEST_F(MultiplayerGuideTest, GivesUpOnAPlayerThatStaysAway) {
    for (const std::string_view model : kModels) {
        EXPECT_EQ(fixture.lua("return leaveGuide('" + std::string(model) + "')"), "gone true") << model;
    }
}

} // namespace haylen::lua::net
