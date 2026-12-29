#include <gtest/gtest.h>

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/AuthenticatorsClient.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchmakersClient.hpp"
#include "haylen/net/TransportsClient.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/HeldAuthenticator.hpp"
#include "support/LocalTransport.hpp"
#include "support/LuaFixture.hpp"
#include "support/MemoryMatchmaker.hpp"
#include "support/Owners.hpp"

namespace haylen::lua::net {

// A script reaches the transports, the matchmakers and the authenticators that plugins add by name, as the network of a store would come.
class NetworkExtensionsTest : public ::testing::Test {
  protected:
    NetworkExtensionsTest() {
        haylen::core::Engine& engine = fixture.engine();
        engine.getClient<haylen::net::TransportsClient>().add("test.Local", transport.getClient(), test::Owners::make(engine));
        engine.getClient<haylen::net::MatchmakersClient>().add("test.Lobbies", matchmaker.getClient(), test::Owners::make(engine));
        engine.getClient<haylen::net::AuthenticatorsClient>().add("test.Account", authenticator.getClient(), test::Owners::make(engine));
    }

    // The engine keeps the entries until it stops, so the providers outlive the fixture.
    std::shared_ptr<haylen::net::LocalNetwork> network = haylen::net::LocalNetwork::create({});
    test::LocalTransport transport{network};
    test::MemoryMatchmaker matchmaker;
    test::HeldAuthenticator authenticator;
    test::LuaFixture fixture;
};

TEST_F(NetworkExtensionsTest, OpensAPeerOfATransportAndMeetsInALobbyFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newPeer('test.Local', 'server', {region = 'south'})
        client = net.newPeer('test.Local', 'client', {})
        host = net.hostLobby('test.Lobbies', {maxMembers = 2, visibility = 'public', data = {mode = 'race'}})
        require('async').spawn(function()
            found = net.findLobbiesAsync('test.Lobbies', {filter = {mode = 'race'}}):await()
        end)
    )");
    // clang-format on
    network->advance(0.1);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(found ~= nil)") == "true"; }));

    EXPECT_EQ(fixture.lua("local joined = server:receive()[1] return joined.kind .. ' ' .. joined.player .. ' ' .. client.role"), "joined 2 client");
    EXPECT_EQ(fixture.lua("return #found .. ' ' .. found[1].id .. ' ' .. found[1].memberCount .. ' ' .. found[1].maxMembers .. ' ' .. found[1].data.mode"), "1 room-1 1 2 race");
    EXPECT_EQ(fixture.lua("return host.state .. ' ' .. host.id .. ' ' .. host.inviteCode .. ' ' .. host.owner .. ' ' .. host.localMember .. ' ' .. host.maxMembers"), "entered room-1 CODE1 player-1 player-1 2");

    fixture.runLua("guest = net.joinLobby('test.Lobbies', host.inviteCode) host:receive()");
    EXPECT_EQ(fixture.lua("local kinds = {} for _, event in ipairs(guest:receive()) do kinds[#kinds + 1] = event.kind .. ':' .. event.member end return table.concat(kinds, ' ')"), "entered:player-2 ownerChanged:player-1 joined:player-1 joined:player-2");
    EXPECT_EQ(fixture.lua("return #guest.members .. ' ' .. guest.members[2].name .. ' ' .. guest.data.mode"), "2 Player 2 race");

    fixture.runLua("host:replaceData({mode = 'race', round = 2}) host:close()");
    EXPECT_EQ(fixture.lua("local kinds = {} for _, event in ipairs(guest:receive()) do kinds[#kinds + 1] = event.kind end return table.concat(kinds, ' ') .. ' ' .. guest.data.round .. ' ' .. guest.owner .. ' ' .. host.state"), "dataChanged left ownerChanged 2 player-2 closed");

    fixture.runLua("late = net.joinLobby('test.Lobbies', 'CODE7')");
    EXPECT_EQ(fixture.lua("return late.state .. ': ' .. late.failure.code .. ' ' .. late.failure.message"), "failed: notFound No lobby has this ID or invite code.");
    EXPECT_NE(fixture.lua("local _, failure = pcall(net.newPeer, 'test.Missing', 'server') return failure.code .. ': ' .. failure.message").find(R"(notFound: No transport is named "test.Missing". Add the plugin that provides it to the app.)"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newPeer('test.Local', 'server', 5)").find("table expected, got number"), std::string::npos);
    EXPECT_NE(fixture.lua("net.hostLobby('test.Lobbies', {seats = 2})").find(R"(Unknown option "seats".)"), std::string::npos);
    EXPECT_NE(fixture.lua("local _, failure = pcall(host.replaceData, host, {mode = 'tag'}) return failure.code .. ': ' .. failure.message").find("notOpen: The player is not in the lobby, which has not entered yet, failed or closed."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NetworkExtensionsTest, PlaysThroughTheDoorAndTheMembersOfALobbyFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        host = net.joinOrHostLobby('test.Lobbies', {filter = {mode = 'duel'}, maxMembers = 3, data = {map = 'ice'}, memberData = {ready = true}})
        guest = net.joinOrHostLobby('test.Lobbies', {filter = {mode = 'duel'}, memberData = {ready = false}})
        old = net.joinLobby('test.Lobbies', host.inviteCode, {appVersion = '0.9.0'})
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return host.data.mode .. ' ' .. host.data.map .. ' ' .. tostring(guest.id == host.id) .. ' ' .. old.failure.code"), "duel ice true versionMismatch");
    EXPECT_EQ(fixture.lua("return tostring(guest.members[1].data.ready) .. ' ' .. tostring(host.members[2].data.ready)"), "true false");

    fixture.runLua("host:receive() guest:receive() guest:replaceMemberData({ready = true}) host:lock() late = net.joinLobby('test.Lobbies', host.inviteCode)");
    EXPECT_EQ(fixture.lua("return tostring(host.members[2].data.ready) .. ' ' .. tostring(guest.locked) .. ' ' .. late.failure.code"), "true true lobbyLocked");
    fixture.runLua("host:unlock() host:transferOwnership(guest.localMember)");
    EXPECT_EQ(fixture.lua("local kinds = {} for _, event in ipairs(guest:receive()) do kinds[#kinds + 1] = event.kind end return table.concat(kinds, ' ') .. ' ' .. tostring(host.locked)"), "memberDataChanged lockChanged lockChanged ownerChanged false");

    fixture.runLua("guest:removeMember(host.localMember)");
    EXPECT_EQ(fixture.lua("local events = host:receive() return events[#events].kind .. ' ' .. events[#events].code .. ' ' .. host.state .. ' ' .. host.failure.code"), "closed removed closed removed");
    EXPECT_NE(fixture.lua("local _, failure = pcall(guest.removeMember, guest, 'nobody') return failure.code .. ': ' .. failure.message").find(R"(notFound: No other member of the lobby has the ID "nobody".)"), std::string::npos);
    EXPECT_NE(fixture.lua("local _, failure = pcall(net.joinOrHostLobby, 'test.Lobbies', {filter = {mode = 'duel'}, data = {mode = 'race'}}) return failure.code .. ': ' .. failure.message").find("invalid: The data of the lobby and the filter hold different values"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A scene that ends leaves its lobbies and closes its peers, and the plugins never see its owner among their options.
TEST_F(NetworkExtensionsTest, LeavesALobbyAndClosesAPeerWithTheirOwner) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        match = {}
        options = {region = 'south', owner = match}
        server = net.newPeer('test.Local', 'server', options)
        kept = options.owner == match
        options = nil
        host = net.hostLobby('test.Lobbies', {owner = match})
        stays = net.hostLobby('test.Lobbies')
        guest = net.joinLobby('test.Lobbies', stays.inviteCode, {owner = match})
        match = nil
        collectgarbage()
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(kept) .. ' ' .. host.state .. ' ' .. guest.state .. ' ' .. stays.state .. ' ' .. #stays.members"), "true closed closed entered 1");
    EXPECT_NE(fixture.lua("local _, failure = pcall(server.send, server, 2, 'Hello.') return failure.message").find("The owner of the peer ended, so the peer sends nothing more."), std::string::npos);
    EXPECT_EQ(transport.getLastOptions().getKeys().size(), 1U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Whoever finds a shared peer plays over it without closing it, and hears its end once the one who shares it closes it.
TEST_F(NetworkExtensionsTest, SharesAPeerByItsNameFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        server = net.newPeer('test.Local', 'server', {})
        client = net.newPeer('test.Local', 'client', {})
        missing = net.findSharedPeer('test-game.Match')
        shared = net.addSharedPeer('test-game.Match', client)
        net.findSharedPeer('test-game.Match'):close()
        found = net.findSharedPeer('test-game.Match')
        found:send(server.localPlayer, 'Hello.')
    )");
    // clang-format on
    network->advance(0.1);
    EXPECT_EQ(fixture.lua("local events = server:receive() return events[#events].data .. ' ' .. tostring(missing) .. ' ' .. found.role"), "Hello. nil client");

    fixture.runLua("client:close()");
    EXPECT_EQ(fixture.lua("local _, failure = pcall(found.send, found, server.localPlayer, 'Hello.') return failure.code .. ': ' .. failure.message .. ' ' .. tostring(net.findSharedPeer('test-game.Match')) .. ' ' .. tostring(shared.connected)"), "notOpen: Nobody shares this peer anymore, so it sends nothing more. nil false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The lobbies of a server of the app are a matchmaker and a transport like those of a store, and end with the owner of the connection.
TEST_F(NetworkExtensionsTest, MeetsAndPlaysThroughALobbyServerFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        holder = {}
        lobbies = net.newLobbyServer({maxMembers = 8, resumeWindow = 0.5})
        lobbies:addPeer(net.newPeer('test.Local', 'server'))
        first = net.connectLobbies('test.First', {peer = net.newPeer('test.Local', 'client'), playerName = 'Ana', owner = holder})
        second = net.connectLobbies('test.Second', {peer = net.newPeer('test.Local', 'client'), playerName = 'Bruno'})
        host = net.hostLobby('test.First', {maxMembers = 2, data = {mode = 'race'}})
    )");
    const auto playUntil = [this](const std::string& condition) {
        return fixture.frameUntil([this, &condition] {
            network->advance(0.1);
            return fixture.lua("return tostring(" + condition + ")") == "true";
        });
    };
    // clang-format on
    ASSERT_TRUE(playUntil("host.state == 'entered'"));
    fixture.runLua("guest = net.joinLobby('test.Second', host.inviteCode)");
    ASSERT_TRUE(playUntil("#host.members == 2 and #guest.members == 2"));
    EXPECT_EQ(fixture.lua("return host.members[1].name .. ' ' .. host.members[2].name .. ' ' .. guest.data.mode .. ' ' .. first.state"), "Ana Bruno race open");
    fixture.runLua("host:replaceData({})");
    ASSERT_TRUE(playUntil("guest.data.mode == nil"));
    EXPECT_NE(fixture.lua("net.newPeer('test.Second', 'server', {lobby = guest.id})").find("Only the owner of the lobby opens the peer of its server."), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        server = net.newPeer('test.First', 'server', {lobby = host.id})
        client = net.newPeer('test.Second', 'client', {lobby = guest.id})
        heard = {}
        function listen()
            for _, event in ipairs(server:receive()) do heard[#heard + 1] = event end
            return #heard
        end
    )");
    // clang-format on
    ASSERT_TRUE(playUntil("listen() == 1"));
    fixture.runLua("client:send(server.localPlayer, 'Move left.')");
    ASSERT_TRUE(playUntil("listen() == 2"));
    EXPECT_EQ(fixture.lua("return heard[1].kind .. ' ' .. heard[2].data .. ' ' .. tostring(client:stats(server.localPlayer).relayed)"), "joined Move left. true");
    EXPECT_EQ(fixture.lua("local stats = lobbies:stats() return stats.players .. ' ' .. stats.lobbies .. ' ' .. stats.members .. ' ' .. tostring(stats.relayedBytes > 0)"), "2 1 2 true");

    fixture.runLua("holder = nil collectgarbage() collectgarbage()");
    ASSERT_TRUE(playUntil("first.state == 'closed'"));
    fixture.runLua("lobbies:close()");
    ASSERT_TRUE(playUntil("second.state == 'reconnecting'"));
    EXPECT_EQ(fixture.lua("return guest.state"), "entered");
    ASSERT_TRUE(playUntil("second.state == 'closed'"));
    EXPECT_EQ(fixture.lua("return second.failure.message .. ' ' .. guest.state"), "The connection to the lobby server ended. closed");
    EXPECT_NE(fixture.lua("net.connectLobbies('test.Third', {playerName = 'Ana'})").find("The option \"peer\" of \"connectLobbies\" is missing."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A lobby server works in every frame by itself, so it serves its players until its owner ends, whether or not a script holds it.
TEST_F(NetworkExtensionsTest, ServesTheLobbiesUntilTheOwnerOfTheServerEnds) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        holder = {}
        net.newLobbyServer({owner = holder}):addPeer(net.newPeer('test.Local', 'server'))
        collectgarbage() collectgarbage()
        player = net.connectLobbies('test.First', {peer = net.newPeer('test.Local', 'client')})
    )");
    const auto playUntil = [this](const std::string& condition) {
        return fixture.frameUntil([this, &condition] {
            network->advance(0.1);
            return fixture.lua("return tostring(" + condition + ")") == "true";
        });
    };
    // clang-format on
    ASSERT_TRUE(playUntil("player.state == 'open'"));

    fixture.runLua("holder = nil collectgarbage() collectgarbage()");
    ASSERT_TRUE(playUntil("player.state == 'closed'"));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Two players whose networks let them reach each other leave the server once their connection over UDP opened, and the server then carries nothing of their match.
TEST_F(NetworkExtensionsTest, PlaysDirectlyWithTheMembersOfALobbyFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        stun = net.newUdpSession({role = 'server', host = '127.0.0.1'})
        stunPeer = stun:addPeer()
        lobbies = net.newLobbyServer({maxMembers = 8})
        lobbies:addPeer(net.newPeer('test.Local', 'server'))
        heard = {}
        function reaches(peer, player)
            peer:receive()
            local known, stats = pcall(peer.stats, peer, player)
            return known and not stats.relayed
        end
        function listen()
            for _, event in ipairs(server:receive()) do heard[#heard + 1] = event.data end
            return #heard
        end
    )");
    const auto playUntil = [this](const std::string& condition) {
        return fixture.frameUntil([this, &condition] {
            network->advance(0.1);
            return fixture.lua("return tostring(" + condition + ")") == "true";
        });
    };
    ASSERT_TRUE(playUntil("stun.port > 0"));
    fixture.runLua(R"(
        servers = {{urls = {'stun:127.0.0.1:' .. stun.port}}}
        first = net.connectLobbies('test.First', {peer = net.newPeer('test.Local', 'client'), iceServers = servers})
        second = net.connectLobbies('test.Second', {peer = net.newPeer('test.Local', 'client'), iceServers = servers})
        host = net.hostLobby('test.First', {maxMembers = 2})
    )");
    ASSERT_TRUE(playUntil("host.state == 'entered'"));
    fixture.runLua("guest = net.joinLobby('test.Second', host.inviteCode)");
    ASSERT_TRUE(playUntil("#host.members == 2 and guest.state == 'entered'"));
    fixture.runLua(R"(
        server = net.newPeer('test.First', 'server', {lobby = host.id})
        client = net.newPeer('test.Second', 'client', {lobby = guest.id})
    )");
    // clang-format on

    ASSERT_TRUE(playUntil("reaches(client, server.localPlayer) and reaches(server, client.localPlayer)"));
    fixture.runLua("carried = lobbies:stats().relayedBytes client:send(server.localPlayer, 'Move left.')");
    ASSERT_TRUE(playUntil("listen() == 1"));
    EXPECT_EQ(fixture.lua("return heard[1] .. ' ' .. tostring(lobbies:stats().relayedBytes == carried)"), "Move left. true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NetworkExtensionsTest, SignsThePlayerInAndOutFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        require('async').spawn(function()
            account = net.signInAsync('test.Account', {parameters = {silent = true}}):await()
            failures = {}
            for index = 1, 4 do
                local _, message, failure = net.signInAsync('test.Account'):await()
                failures[index] = failure.code .. ': ' .. message
            end
        end)
    )");
    // clang-format on
    ASSERT_EQ(authenticator.getWaitingCount(), 1U);
    EXPECT_EQ(authenticator.getLastOptions(), haylen::core::Variant::fromMap({{"silent", haylen::core::Variant::fromBool(true)}}));
    authenticator.answer("account-7", "Ana", "proof");
    ASSERT_TRUE(fixture.frameUntil([&] { return authenticator.getWaitingCount() == 1; }));
    for (const auto& [code, message] : std::to_array<std::pair<std::string_view, std::string_view>>({{"cancelled", ""}, {"offline", "The device has no network."}, {"test.banned", "The account is banned."}, {"", "The service is down."}})) {
        ASSERT_TRUE(fixture.frameUntil([&] { return authenticator.getWaitingCount() == 1; }));
        authenticator.fail(code, message);
    }
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return #failures") == "4"; }));

    EXPECT_EQ(fixture.lua("return account.id .. ' ' .. account.name .. ' ' .. account.ticket"), "account-7 Ana proof");
    EXPECT_EQ(fixture.lua("return table.concat(failures, ' ')"), "cancelled: The player turned the sign-in down. offline: The device has no network. test.banned: The account is banned. failed: The service is down.");
    fixture.runLua("net.signOut('test.Account')");
    EXPECT_EQ(authenticator.getSignOutCount(), 1U);
    EXPECT_NE(fixture.lua("net.signInAsync('test.Account', {silent = true})").find(R"(Unknown option "silent".)"), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A sign-in that its owner or its cancellation gives up rejects at once, and the answer that the authenticator sends later reaches nothing.
TEST_F(NetworkExtensionsTest, GivesUpASignInWhenTheOwnerOrTheCancellationEndsFirst) {
    test::GiveUpCheck check(fixture);
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        giveUp('net.signInAsync', 'owner', net.signInAsync('test.Account', {owner = owner}))
        giveUp('net.signInAsync', 'cancel', net.signInAsync('test.Account', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on

    EXPECT_EQ(check.settle(), "");
    authenticator.answer("account-7", "Ana", "");
    authenticator.fail("failed", "The service is down.");
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::net
