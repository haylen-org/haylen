#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorsClient.hpp"
#include "haylen/net/LocalNetwork.hpp"
#include "haylen/net/MatchmakersClient.hpp"
#include "haylen/net/TransportsClient.hpp"
#include "support/GiveUpCheck.hpp"
#include "support/HeldAuthenticator.hpp"
#include "support/LocalTransport.hpp"
#include "support/LuaFixture.hpp"
#include "support/MemoryMatchmaker.hpp"

namespace haylen::lua::net {

// A script reaches the transports, the matchmakers and the authenticators that plugins add by name, as the network of a store would come.
class NetworkExtensionsTest : public ::testing::Test {
  protected:
    NetworkExtensionsTest() {
        haylen::core::Engine& engine = fixture.engine();
        static_cast<void>(engine.getClient<haylen::net::TransportsClient>().add("test.Local", transport.getClient(), 0));
        static_cast<void>(engine.getClient<haylen::net::MatchmakersClient>().add("test.Lobbies", matchmaker.getClient(), 0));
        static_cast<void>(engine.getClient<haylen::net::AuthenticatorsClient>().add("test.Account", authenticator.getClient(), 0));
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
        client = net.newPeer('test.Local', 'client')
        host = net.hostLobby('test.Lobbies', {maxMembers = 2, visibility = 'public', data = {mode = 'race'}})
        require('async').spawn(function()
            found = net.findLobbiesAsync('test.Lobbies', {filter = {mode = 'race'}}):await()
        end)
    )");
    // clang-format on
    network->advance(0.1);
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(found ~= nil)") == "true"; }));

    EXPECT_EQ(fixture.lua("local joined = server:receive()[1] return joined.kind .. ' ' .. joined.player .. ' ' .. client.role"), "joined 2 client");
    EXPECT_EQ(fixture.lua("return #found .. ' ' .. found[1].lobby .. ' ' .. found[1].members .. ' ' .. found[1].maxMembers .. ' ' .. found[1].data.mode"), "1 room-1 1 2 race");
    EXPECT_EQ(fixture.lua("return host.state .. ' ' .. host.id .. ' ' .. host.code .. ' ' .. host.owner .. ' ' .. host.localMember .. ' ' .. host.maxMembers"), "entered room-1 CODE1 player-1 player-1 2");

    fixture.runLua("guest = net.joinLobby('test.Lobbies', host.code) host:receive()");
    EXPECT_EQ(fixture.lua("local kinds = {} for _, event in ipairs(guest:receive()) do kinds[#kinds + 1] = event.kind .. ':' .. event.member end return table.concat(kinds, ' ')"), "entered:player-2 ownerChanged:player-1 joined:player-1 joined:player-2");
    EXPECT_EQ(fixture.lua("return #guest.members .. ' ' .. guest.members[2].name .. ' ' .. guest.data.mode"), "2 Player 2 race");

    fixture.runLua("host:replaceData({mode = 'race', round = 2}) host:close()");
    EXPECT_EQ(fixture.lua("local kinds = {} for _, event in ipairs(guest:receive()) do kinds[#kinds + 1] = event.kind end return table.concat(kinds, ' ') .. ' ' .. guest.data.round .. ' ' .. guest.owner .. ' ' .. host.state"), "dataChanged left ownerChanged 2 player-2 closed");

    fixture.runLua("late = net.joinLobby('test.Lobbies', 'CODE7')");
    EXPECT_EQ(fixture.lua("return late.state .. ': ' .. late.message"), "failed: No lobby has this ID or invite code.");
    EXPECT_NE(fixture.lua("local _, failure = pcall(net.newPeer, 'test.Missing', 'server') return failure.code .. ': ' .. failure.message").find(R"(notFound: No transport is named "test.Missing". Add the plugin that provides it to the app.)"), std::string::npos);
    EXPECT_NE(fixture.lua("net.newPeer('test.Local', 'server', 5)").find("The local transport takes a map of options."), std::string::npos);
    EXPECT_NE(fixture.lua("net.hostLobby('test.Lobbies', {seats = 2})").find(R"(Unknown option "seats".)"), std::string::npos);
    EXPECT_NE(fixture.lua("local _, failure = pcall(host.replaceData, host, {mode = 'tag'}) return failure.code .. ': ' .. failure.message").find("notOpen: The player is not in the lobby, which has not entered yet, failed or closed."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(NetworkExtensionsTest, SignsThePlayerInAndOutFromLua) {
    // clang-format off
    fixture.runLua(R"(
        net = require('haylen.net')
        require('async').spawn(function()
            account = net.signInAsync('test.Account', {parameters = {silent = true}}):await()
            local _, message, failure = net.signInAsync('test.Account'):await()
            refused = failure.code .. ': ' .. message
        end)
    )");
    // clang-format on
    ASSERT_EQ(authenticator.getWaitingCount(), 1U);
    EXPECT_EQ(authenticator.getLastOptions(), haylen::core::Variant::fromMap({{"silent", haylen::core::Variant::fromBool(true)}}));
    authenticator.answer(haylen::net::AuthenticatorClient::Outcome::SignedIn, "account-7", "Ana", "proof");
    ASSERT_TRUE(fixture.frameUntil([&] { return authenticator.getWaitingCount() == 1; }));
    authenticator.answer(haylen::net::AuthenticatorClient::Outcome::Cancelled, "", "", "");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return tostring(refused ~= nil)") == "true"; }));

    EXPECT_EQ(fixture.lua("return account.account .. ' ' .. account.name .. ' ' .. account.ticket"), "account-7 Ana proof");
    EXPECT_EQ(fixture.lua("return refused"), "cancelled: The player turned the sign-in down.");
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
    authenticator.answer(haylen::net::AuthenticatorClient::Outcome::SignedIn, "account-7", "Ana", "");
    authenticator.answer(haylen::net::AuthenticatorClient::Outcome::Failed, "", "", "");
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::net
