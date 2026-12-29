#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::audio {

class AcousticsTest : public haylen::audio::MixerFixture {
  protected:
    // An engine whose Lua state holds audio, the buses of the rooms and a hall, and a looping voice in the world.
    [[nodiscard]] static std::unique_ptr<test::LuaFixture> makeEngine() {
        const std::vector<std::uint8_t> hit = test::TestFiles::wav(kRate, 1, makeSignal(4800, 1, 0.5F));
        auto fixture = std::make_unique<test::LuaFixture>(std::map<std::string, std::string>{{"content/sfx/hit.wav", std::string(hit.begin(), hit.end())}});
        fixture->runLua("audio = require('haylen.audio') hit = require('haylen.assets').load('sfx/hit.wav') audio.addBus('rooms') audio.addBus('hall') voice = audio.play(hit, {bus = 'rooms', loop = true, position = {0, 0, -1}})");
        return fixture;
    }
};

TEST_F(AcousticsTest, OccludesSendsAndMovesAVoice) {
    const auto fixture = makeEngine();
    fixture->runLua("voice.occlusion = {direct = 0.5, reverb = 0.25}");
    EXPECT_EQ(fixture->lua("return voice.occlusion.direct .. ' ' .. voice.occlusion.reverb"), "0.5 0.25");

    fixture->runLua("voice:setSend('hall', 0.75)");
    EXPECT_EQ(fixture->lua("return voice:send('hall') .. ' ' .. voice.bus"), "0.75 rooms");

    fixture->runLua("voice.bus = 'hall'");
    EXPECT_EQ(fixture->lua("return voice.bus .. ' ' .. voice:send('hall')"), "hall 0.0");

    EXPECT_NE(fixture->lua("voice.occlusion = {direct = 0.5, wall = 1}").find("Unknown option \"wall\"."), std::string::npos);
    EXPECT_NE(fixture->lua("voice:setSend('cellar', 1)").find("The audio bus \"cellar\" does not exist."), std::string::npos);
    EXPECT_NE(fixture->lua("flat = audio.play(hit, {loop = true}) flat.occlusion = {direct = 1}").find("Only a positional voice takes occlusion"), std::string::npos);
}

TEST_F(AcousticsTest, ZonesRouteVoicesUntilRemovedOrTheirOwnerEnds) {
    const auto fixture = makeEngine();
    fixture->runLua("owner = {} cave = audio.addZone({shape = 'sphere', center = {0, 0, -1}, radius = 2, bus = 'hall', owner = owner})");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return voice.bus .. ' ' .. cave.shape .. ' ' .. cave.bus .. ' ' .. tostring(cave.active)"), "hall sphere hall true");

    fixture->runLua("cave:set({center = {0, 0, -20}})");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return voice.bus .. ' ' .. cave.center.z"), "rooms -20.0");

    fixture->runLua("cave:set({center = {0, 0, -1}}) owner = nil collectgarbage() collectgarbage()");
    fixture->frames(2);
    EXPECT_EQ(fixture->lua("return voice.bus .. ' ' .. tostring(cave.active)"), "rooms false");

    fixture->runLua("hallway = audio.addZone({center = {0, 0, -1}, halfExtents = {4, 4, 4}, reverbBus = 'hall', send = 0.5})");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return voice.bus .. ' ' .. hallway.reverbBus"), "rooms hall");
    fixture->runLua("level = {} audio.addBus('crypt', {parent = 'rooms', owner = level}) hallway:set({bus = 'crypt'})");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return voice.bus"), "crypt");
    fixture->runLua("level = nil collectgarbage() collectgarbage()");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return voice.bus .. ' ' .. tostring(hallway.bus) .. ' ' .. hallway.reverbBus"), "rooms nil hall");
    fixture->runLua("audio.removeBus('hall') hallway:remove()");
    EXPECT_NE(fixture->lua("audio.removeBus('hall')").find("The audio bus \"hall\" does not exist."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.removeBus('sfx')").find("Every mixer keeps the audio bus \"sfx\"."), std::string::npos);
    fixture->runLua("audio.addBus('hall')");
    EXPECT_EQ(fixture->lua("return tostring(hallway.active) .. ' ' .. tostring(hallway.center)"), "false nil");

    EXPECT_NE(fixture->lua("audio.addZone({center = {0, 0, 0}, bus = 'cellar'})").find("The audio bus \"cellar\" does not exist."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.addZone({center = {0, 0, 0}, bus = 'hall', colour = 'red'})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.addZone({center = {0, 0, 0}})").find("error: "), std::string::npos);
}

TEST_F(AcousticsTest, MakesEarlyReflections) {
    const auto fixture = makeEngine();
    fixture->runLua("room = audio.newEffect('earlyReflections', {roomSize = 20, damping = 0.5, wet = 0.25}) audio.addBusEffect('hall', room)");
    EXPECT_EQ(fixture->lua("return room.roomSize .. ' ' .. room.damping .. ' ' .. room.wet .. ' ' .. room.dry .. ' ' .. tostring(room.attached)"), "20.0 0.5 0.25 1.0 true");
    EXPECT_NE(fixture->lua("room.roomSize = 500").find("Early reflections need a room size from 1 to 100 meters."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffect('earlyReflections', {width = 1})").find("Unknown option \"width\"."), std::string::npos);
}

TEST_F(AcousticsTest, AZoneLiesInTheSpaceThatItsPlacesTell) {
    const auto fixture = makeEngine();
    fixture->runLua("m = require('haylen.math') flat = audio.addZone({halfExtents = m.vec2(100, 50), reverbBus = 'hall'}) deep = audio.addZone({center = m.vec3(1, 2, 3), reverbBus = 'hall'})");
    EXPECT_EQ(fixture->lua("return flat.center == m.vec2(0, 0) and deep.center == m.vec3(1, 2, 3)"), "true");
    EXPECT_EQ(fixture->lua("flat:set({center = {5, 6}}) return flat.center == m.vec2(5, 6)"), "true");

    EXPECT_NE(fixture->lua("audio.addZone({center = {0, 0}, halfExtents = {1, 1, 1}, bus = 'hall'})").find("An audio zone lies in two spaces: its \"center\" tells \"plane\" and its \"halfExtents\" tells \"world\"."), std::string::npos);
    EXPECT_NE(fixture->lua("flat:set({center = {1, 2, 3}})").find("its \"space\" tells \"plane\" and its \"center\" tells \"world\"."), std::string::npos);
}

TEST_F(AcousticsTest, BodiesOfA3DWorldOccludeTheVoicesTheyHide) {
    const auto fixture = makeEngine();
    // clang-format off
    fixture->runLua(R"(
        physics3d = require('haylen.physics3d')
        place = require('haylen.nodes').newWorld()
        world = physics3d.world(place, {gravity = {0, 0, 0}})
        wall = world:addBody({type = 'static', shape = physics3d.newBox({6, 6, 0.2}), position = {0, 0, -0.5}})
        occlusion = world:addSoundOcclusion({direct = 0.8, reverb = 0.5, smoothing = 0})
        occlusion:addVoice(voice)
        world:step(1 / 60)
    )");
    // clang-format on
    EXPECT_EQ(fixture->lua("return occlusion:blocked(voice) .. ' ' .. voice.occlusion.reverb .. ' ' .. occlusion.count .. ' ' .. tostring(occlusion:hasVoice(voice))"), "1.0 0.5 1 true");

    fixture->runLua("occlusion.ignore = wall world:step(1 / 60) ignored = occlusion:blocked(voice) held = occlusion.ignore[1] == wall occlusion.ignore = nil world:step(1 / 60) again = occlusion:blocked(voice) occlusion.mask = 2 world:step(1 / 60)");
    EXPECT_EQ(fixture->lua("return ignored .. ' ' .. tostring(held) .. ' ' .. again .. ' ' .. occlusion:blocked(voice) .. ' ' .. occlusion.mask .. ' ' .. tostring(occlusion.sensors)"), "0.0 true 1.0 0.0 2 false");

    fixture->runLua("occlusion:removeVoice(voice)");
    EXPECT_EQ(fixture->lua("return voice.occlusion.direct .. ' ' .. occlusion.count"), "0.0 0");

    fixture->runLua("occlusion:addVoice(voice) occlusion:remove()");
    EXPECT_EQ(fixture->lua("return voice.occlusion.direct .. ' ' .. tostring(occlusion.valid)"), "0.0 false");
    EXPECT_NE(fixture->lua("flat = audio.play(hit, {loop = true}) other = world:addSoundOcclusion() other:addVoice(flat)").find("A 3D sound occlusion follows only a voice that plays in the world of a 3D scene."), std::string::npos);
    EXPECT_NE(fixture->lua("world:addSoundOcclusion({direct = 2})").find("A 3D sound occlusion needs a \"direct\" and a \"reverb\" from 0 to 1."), std::string::npos);
}

TEST_F(AcousticsTest, BodiesOfA2DWorldOccludeTheVoicesTheyHide) {
    const auto fixture = makeEngine();
    // clang-format off
    fixture->runLua(R"(
        physics2d = require('haylen.physics2d')
        place = require('haylen.nodes').newWorld()
        world = physics2d.world(place, {gravity = {0, 0}})
        wall = world:addBody({type = 'static', shape = physics2d.newBox({20, 400}), position = {200, 0}})
        fire = audio.play(hit, {loop = true, x = 400})
        occlusion = world:addSoundOcclusion({direct = 0.8, reverb = 0.5, smoothing = 0})
        occlusion:addVoice(fire)
        world:step(1 / 60)
    )");
    // clang-format on
    EXPECT_EQ(fixture->lua("return occlusion:blocked(fire) .. ' ' .. fire.occlusion.reverb .. ' ' .. occlusion.count .. ' ' .. occlusion.spread"), "1.0 0.5 1 16.0");
    EXPECT_EQ(fixture->lua("occlusion.ignore = wall world:step(1 / 60) local ignored, held = occlusion:blocked(fire), occlusion.ignore[1] == wall occlusion.ignore = nil world:step(1 / 60) return ignored .. ' ' .. tostring(held) .. ' ' .. occlusion:blocked(fire)"), "0.0 true 1.0");
    EXPECT_EQ(fixture->lua("occlusion:remove() return fire.occlusion.direct .. ' ' .. tostring(occlusion.valid)"), "0.0 false");
}

} // namespace haylen::lua::audio
