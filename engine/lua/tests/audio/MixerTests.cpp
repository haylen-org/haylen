#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::audio {

class MixerTest : public haylen::audio::MixerFixture {
  protected:
    // An engine whose Lua state holds audio, the hit sound and a one-second loop.
    [[nodiscard]] static std::unique_ptr<test::LuaFixture> makeEngine() {
        const std::vector<std::uint8_t> hit = test::TestFiles::wav(kRate, 1, makeSignal(4800, 1, 0.5F));
        auto fixture = std::make_unique<test::LuaFixture>(std::map<std::string, std::string>{{"content/sfx/hit.wav", std::string(hit.begin(), hit.end())}});
        fixture->runLua("audio = require('haylen.audio') events = require('haylen.events') haylen = require('haylen') m = require('haylen.math') hit = require('haylen.assets').load('sfx/hit.wav')");
        return fixture;
    }
};

TEST_F(MixerTest, SoundsFollowTheEnginePauseByProcessMode) {
    const auto fixture = makeEngine();
    fixture->runLua("effect = audio.play(hit, {loop = true}) menu = audio.play(hit, {loop = true, processMode = 'always'})");
    EXPECT_EQ(fixture->lua("return effect.processMode .. ' ' .. menu.processMode .. ' ' .. audio.busProcessMode('sfx') .. ' ' .. audio.busProcessMode('music')"), "inherit always pausable always");

    fixture->runLua("haylen.setPaused(true)");
    // clang-format off
    const std::string stats = fixture->lua(R"(
        for _, bus in ipairs(audio.busStats()) do
            if bus.name == 'sfx' then
                return bus.voices .. ' ' .. bus.playing .. ' ' .. bus.paused .. ' ' .. tostring(bus.processing)
            end
        end
    )");
    // clang-format on
    EXPECT_EQ(stats, "2 1 1 false");

    fixture->runLua("haylen.setPaused(false) audio.setBusProcessMode('sfx', 'whenPaused')");
    EXPECT_EQ(fixture->lua("return audio.busProcessMode('sfx')"), "whenPaused");
    EXPECT_NE(fixture->lua("audio.play(hit, {processMode = 'sometimes'})").find("processMode"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.play(hit, {x = 'left'})").find("option \"x\""), std::string::npos);
    EXPECT_NE(fixture->lua("audio.play(hit, {volume = 1, colour = 'red'})").find("Unknown option \"colour\"."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.setBusProcessMode('sfx', 'never')").find("error: "), std::string::npos);
}

TEST_F(MixerTest, PausesEveryVoiceAndReportsInterruptions) {
    const auto fixture = makeEngine();
    fixture->runLua("mine = audio.play(hit, {loop = true}) other = audio.play(hit, {loop = true}) mine:pause() audio.pauseAll() audio.resumeAll()");
    EXPECT_EQ(fixture->lua("return tostring(mine.paused) .. ' ' .. tostring(other.paused)"), "true false");

    fixture->runLua("heard = {} for _, name in ipairs({'audioInterrupted', 'audioResumed', 'audioRouteChanged'}) do events.on(name, function() heard[#heard + 1] = name end) end");
    haylen::audio::Mixer& engineMixer = fixture->engine().getService<haylen::audio::Audio>().getMixer();
    engineMixer.reportDeviceEvent(haylen::audio::Mixer::DeviceEvent::InterruptionBegan);
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return tostring(audio.interrupted()) .. ' ' .. table.concat(heard, ',')"), "true audioInterrupted");
    engineMixer.reportDeviceEvent(haylen::audio::Mixer::DeviceEvent::InterruptionEnded);
    engineMixer.reportDeviceEvent(haylen::audio::Mixer::DeviceEvent::RouteChanged);
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return tostring(audio.interrupted()) .. ' ' .. table.concat(heard, ',')"), "false audioInterrupted,audioResumed,audioRouteChanged");
}

// A line that plays when the interruption begins waits with its voice, so an app that waits for its end skips it.
TEST_F(MixerTest, SkipsALineThatAnInterruptionHolds) {
    const auto fixture = makeEngine();
    // clang-format off
    fixture->runLua(R"(
        line = audio.play(hit, {loop = true})
        events.on('audioInterrupted', function() line:stop() end)
        haylen.spawn(function()
            while line.active do require('haylen.timer').waitAsync(0.01):await() end
            wentOn = audio.interrupted()
        end)
    )");
    // clang-format on
    fixture->frames(3);
    EXPECT_EQ(fixture->lua("return tostring(wentOn)"), "nil");
    fixture->engine().getService<haylen::audio::Audio>().getMixer().reportDeviceEvent(haylen::audio::Mixer::DeviceEvent::InterruptionBegan);
    fixture->frames(5);
    EXPECT_EQ(fixture->lua("return tostring(wentOn)"), "true");
}

TEST_F(MixerTest, RefusesFadesThatAreNotSeconds) {
    const auto fixture = makeEngine();
    fixture->runLua("voice = audio.play(hit, {loop = true})");
    const std::string message = "Audio needs a fade from 0 to 86400 seconds.";
    for (const std::string call : {"voice:stop({fadeOut = math.huge})", "voice:stop({fadeOut = -1})", "audio.stopAll({fadeOut = 0 / 0})", "audio.stopMusic({fadeOut = 1e30})", "audio.setBusVolume('sfx', 1, {fade = 0 / 0})", "audio.play(hit, {fadeIn = 1e30})", "audio.playMusic(hit, {fade = math.huge})"}) {
        EXPECT_NE(fixture->lua(call).find(message), std::string::npos) << call;
    }

    EXPECT_NE(fixture->lua("audio.stopMusic({fade = 1})").find("Unknown option \"fade\"."), std::string::npos);
    EXPECT_EQ(fixture->lua("return voice.active"), "true");
    fixture->runLua("voice:stop({fadeOut = 86400})");
    EXPECT_EQ(fixture->lua("return voice.active"), "false");
}

TEST_F(MixerTest, CreatesAndWiresEffects) {
    const auto fixture = makeEngine();
    // clang-format off
    fixture->runLua(R"(
        lowpass = audio.newEffect('lowpass', {cutoff = 800, q = 1})
        shelf = audio.newEffect('lowShelf', {cutoff = 200, gain = -6})
        echo = audio.newEffect('delay', {time = 0.3, maxTime = 2, feedback = 0.5, wet = 0.4, dry = 0.9})
        hall = audio.newEffect('reverb', {size = 0.7, damping = 0.3, width = 0.8, wet = 0.2, dry = 1})
        plain = audio.newEffect('notch')
    )");
    // clang-format on
    EXPECT_EQ(fixture->lua("return lowpass.kind .. ' ' .. lowpass.cutoff .. ' ' .. lowpass.q .. ' ' .. lowpass.gain .. ' ' .. shelf.gain .. ' ' .. plain.kind"), "lowpass 800.0 1.0 0.0 -6.0 notch");
    EXPECT_EQ(fixture->lua("return echo.time > 0.29 and echo.maxTime == 2 and echo.feedback == 0.5 and echo.wet > 0.39 and echo.dry > 0.89 and echo.tail > 3"), "true");
    EXPECT_EQ(fixture->lua("return hall.size > 0.69 and hall.damping > 0.29 and hall.width > 0.79 and hall.wet > 0.19 and hall.dry == 1 and hall.tail > 1"), "true");

    fixture->runLua("audio.addBusEffect('music', lowpass) audio.addBusEffect('music', hall) lowpass.cutoff = 400 echo.feedback = 0.25 hall.size = 0.2");
    EXPECT_EQ(fixture->lua("local list = audio.busEffects('music') return #list .. ' ' .. tostring(list[1] == lowpass) .. ' ' .. tostring(list[2] == hall) .. ' ' .. tostring(list[1] == hall) .. ' ' .. lowpass.cutoff .. ' ' .. tostring(lowpass.attached)"), "2 true true false 400.0 true");
    fixture->runLua("audio.removeBusEffect('music', lowpass)");
    EXPECT_EQ(fixture->lua("return #audio.busEffects('music') .. ' ' .. tostring(lowpass.attached)"), "1 false");

    fixture->runLua("voice = audio.play(hit, {effects = {echo, shelf}})");
    EXPECT_EQ(fixture->lua("local list = voice.effects return #list .. ' ' .. tostring(list[1] == echo) .. ' ' .. tostring(list[2] == shelf)"), "2 true true");
    fixture->runLua("voice:removeEffect(shelf) voice:addEffect(lowpass)");
    EXPECT_EQ(fixture->lua("local list = voice.effects return #list .. ' ' .. tostring(list[2] == lowpass)"), "2 true");

    const std::string refused = fixture->lua("audio.newEffect('vocoder')");
    EXPECT_NE(refused.find("The audio effect must be \"lowpass\", "), std::string::npos) << refused;
    EXPECT_NE(refused.find("not \"vocoder\"."), std::string::npos) << refused;
    EXPECT_NE(fixture->lua("audio.newEffect('lowpass', {gain = 3})").find("Unknown option \"gain\""), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffect('delay', {time = 5})").find("A delay time must be between 0"), std::string::npos);
    EXPECT_NE(fixture->lua("lowpass.gain = 2").find("Only peak and shelf filters have a gain."), std::string::npos);
    EXPECT_NE(fixture->lua("hall.width = 2").find("A reverb width must be between 0 and 1."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.addBusEffect('sfx', hall)").find("already processes another bus or voice"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.addBusEffect('sfx', hit)").find("A bus takes an audio effect or a list of audio effects and descriptions of them."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.play(hit, {effects = {hit}})").find("The option \"effects\" must be a list of audio effects and descriptions of them."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.play(hit, {effects = 3})").find("The option \"effects\" must be a list of audio effects and descriptions of them."), std::string::npos);
    EXPECT_NE(fixture->lua("return echo.cutoff").find("haylen.Delay\" has no member \"cutoff\""), std::string::npos);
}

TEST_F(MixerTest, ChainsOfEffectsComeFromDescriptions) {
    const auto fixture = makeEngine();
    // clang-format off
    fixture->runLua(R"(
        echo = audio.newEffect('delay', {time = 0.1})
        chain = audio.newEffects({
            {kind = 'compressor', name = 'glue', threshold = -18, ratio = 3},
            {kind = 'distortion', shape = 'hard', drive = 6},
            echo,
            {kind = 'chorus', name = 'width', rate = 0.5},
            {kind = 'flanger', feedback = -0.5},
            {kind = 'gain', name = 'level', volume = 0.8, pan = -0.25},
            {kind = 'pitchShift', semitones = -5},
            {kind = 'bitcrusher', bits = 6, downsample = 2},
        })
    )");
    // clang-format on
    EXPECT_EQ(fixture->lua("return #chain .. ' ' .. tostring(chain.glue == chain[1]) .. ' ' .. tostring(chain[3] == echo) .. ' ' .. tostring(chain.width == chain[4]) .. ' ' .. tostring(chain.level == chain[6])"), "8 true true true true");
    EXPECT_EQ(fixture->lua("return table.concat({getmetatable(chain[1]), getmetatable(chain[2]), getmetatable(chain[5]), getmetatable(chain[7]), getmetatable(chain[8])}, ' ')"), "haylen.Compressor haylen.Distortion haylen.Flanger haylen.PitchShift haylen.Bitcrusher");
    EXPECT_EQ(fixture->lua("return chain.glue.threshold .. ' ' .. chain.glue.ratio .. ' ' .. chain[2].shape .. ' ' .. chain.level.pan .. ' ' .. chain[7].semitones .. ' ' .. chain[8].bits"), "-18.0 3.0 hard -0.25 -5.0 6.0");

    // A bus takes the chain in one call, in order, and tweens animate the parameters of its effects.
    fixture->runLua("audio.addBusEffect('music', chain) tween = require('haylen.tween') tween.to(chain.level, 0.5, {volume = 0.2}) lowpass = audio.newEffect('lowpass', {cutoff = 2000}) tween.to(lowpass, 0.5, {cutoff = 500})");
    EXPECT_EQ(fixture->lua("local list = audio.busEffects('music') return #list .. ' ' .. tostring(list[1] == chain.glue) .. ' ' .. tostring(list[8] == chain[8]) .. ' ' .. tostring(chain.glue.attached)"), "8 true true true");
    fixture->frames(15);
    EXPECT_EQ(fixture->lua("return lowpass.cutoff < 2000 and lowpass.cutoff > 500"), "true");
    fixture->frames(25);
    EXPECT_EQ(fixture->lua("return string.format('%.2f %.1f %.1f', chain.level.volume, chain.glue.reduction, lowpass.cutoff)"), "0.20 0.0 500.0");

    // A chain whose last effect is taken joins no effect at all, so the app adds it again once it changed the chain.
    EXPECT_NE(fixture->lua("spare = audio.newEffect('gain') audio.addBusEffect('sfx', {spare, echo})").find("already processes another bus or voice"), std::string::npos);
    EXPECT_EQ(fixture->lua("audio.addBusEffect('sfx', {spare}) return #audio.busEffects('sfx') .. ' ' .. tostring(spare.attached)"), "1 true");

    // A voice takes descriptions in its effects too.
    fixture->runLua("voice = audio.play(hit, {effects = {{kind = 'lowpass', cutoff = 600}, {kind = 'gain', volume = 0.5}}})");
    EXPECT_EQ(fixture->lua("local list = voice.effects return #list .. ' ' .. getmetatable(list[1]) .. ' ' .. list[1].cutoff .. ' ' .. list[2].volume"), "2 haylen.FilterEffect 600.0 0.5");

    EXPECT_NE(fixture->lua("audio.newEffects({{cutoff = 600}})").find("Entry 1 of the chain describes an effect without the string \"kind\" that names it."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffects({{kind = 'gain', volume = 1, wet = 1}})").find("Unknown option \"wet\"."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffects({{kind = 'gain', name = 3}})").find("The name of entry 1 of the chain must be a string."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffects({3})").find("The effects of a chain are a list of audio effects and descriptions of them."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffect('compressor', {ratio = 50})").find("A compressor ratio must be from 1 to 20."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffect('distortion', {shape = 'fold'})").find("fold"), std::string::npos);
}

TEST_F(MixerTest, SpatializesAndFollowsCameras) {
    const auto fixture = makeEngine();
    fixture->runLua("audio.setSpatialization({space = 'plane', model = 'inverse', minDistance = 50, rolloff = 2, doppler = 1, speedOfSound = 1000, panDistance = 300})");
    // clang-format off
    EXPECT_EQ(fixture->lua(R"(
        local settings = audio.spatialization('plane')
        return table.concat({settings.model, settings.minDistance, settings.maxDistance, settings.rolloff, settings.panDistance, settings.doppler, settings.speedOfSound}, ' ')
    )"), "inverse 50.0 1500.0 2.0 300.0 1.0 1000.0");
    // clang-format on
    EXPECT_NE(fixture->lua("audio.setSpatialization({space = 'plane', model = 'cubic'})").find("model"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.setSpatialization({space = 'plane', minDistance = 0})").find("need a minimum distance above 0"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.setSpatialization({space = 'plane', range = 3})").find("Unknown option \"range\""), std::string::npos);

    // A 2D camera gives the listener that hears what its view shows, at its position plus its offset.
    fixture->runLua("camera = require('haylen.graphics2d').newCamera() camera.x = 120 camera.y = 80 camera.offset = {10, 0} audio.setListener(camera:audioListener())");
    EXPECT_EQ(fixture->lua("local listener = audio.listener() return listener.position.x .. ',' .. listener.position.y .. ',' .. listener.position.z"), "130.0,80.0,0.0");
}

// Voices of a 3D scene sound in meters with the settings of the world: the ear on their side, the fade of their distance, their cone and the Doppler effect at the speed of sound of air.
TEST_F(MixerTest, PlacesVoicesInTheWorldOfA3DScene) {
    const auto fixture = makeEngine();
    // clang-format off
    EXPECT_EQ(fixture->lua(R"(
        local settings = audio.spatialization('world')
        local text = table.concat({settings.space, settings.model, settings.minDistance, settings.maxDistance, settings.panDistance, settings.doppler, settings.speedOfSound}, ' ')
        return text .. string.format(' %.2f %.2f', settings.airAbsorption, audio.spatialization('plane').airAbsorption)
    )"), "world inverse 1.0 500.0 1.0 1.0 343.0 0.05 0.00");
    // clang-format on

    fixture->runLua("voice = audio.play(hit, {loop = true, position = {2, 0, 0}})");
    EXPECT_EQ(fixture->lua("local mix = voice.spatialMix return string.format('%.2f %.2f %.2f %.2f %.2f %.2f', mix.gain, mix.pan, mix.left, mix.right, mix.azimuth, mix.spread)"), "0.50 1.00 0.00 0.50 1.57 0.00");
    fixture->runLua("voice.lowFrequencySend = 0.5");
    EXPECT_EQ(fixture->lua("return voice.lowFrequencySend"), "0.5");
    EXPECT_NE(fixture->lua("voice.lowFrequencySend = 2").find("Audio needs a low-frequency send from 0 to 1."), std::string::npos);
    fixture->runLua("voice.position = m.vec3(-2, 0, 0)");
    EXPECT_EQ(fixture->lua("local mix = voice.spatialMix return string.format('%.2f %.2f %.2f', mix.pan, mix.left, mix.right) .. ' ' .. voice.emitter.space"), "-1.00 0.50 0.00 world");

    // The speaker faces away from the listener, which hears its outer gains, with highs that the air between them muffles too, and it comes closer at a tenth of the speed of sound.
    fixture->runLua("voice.emitter = {space = 'world', position = {0, 0, -10}, direction = {0, 0, -1}, cone = {innerAngle = math.pi / 2, outerAngle = math.pi, outerGain = 0.25, outerHighGain = 0.5}, velocity = {0, 0, 34.3}}");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("local mix = voice.spatialMix local emitter = voice.emitter return string.format('%.3f %.4f %.3f %s %.2f %.2f %.1f', mix.gain, mix.pitch, mix.highGain, emitter.space, emitter.cone.outerGain, emitter.cone.outerHighGain, emitter.velocity.z)"), "0.025 1.1111 0.475 world 0.25 0.50 34.3");

    // A camera of 3D that looks along `+x` hears a voice at `+z` on its right.
    fixture->runLua("side = audio.play(hit, {loop = true, position = {0, 0, 2}, velocity = {0, 0, 0}}) camera = require('haylen.graphics3d').newCamera({position = {0, 0, 0}, target = {1, 0, 0}}) audio.setListener(camera:audioListener())");
    fixture->frames(1);
    EXPECT_EQ(fixture->lua("return string.format('%.2f', side.spatialMix.pan)"), "1.00");

    // The plane keeps its own settings, which a change of the world leaves alone, and its voices keep their space.
    fixture->runLua("audio.setSpatialization({space = 'world', model = 'linear', minDistance = 0, maxDistance = 20}) flat = audio.play(hit, {loop = true, x = 10, y = 20}) flat.position = m.vec2(30, 40)");
    EXPECT_EQ(fixture->lua("return audio.spatialization('world').model .. ' ' .. audio.spatialization('plane').maxDistance .. ' ' .. flat.emitter.space .. ' ' .. flat.emitter.position.x"), "linear 1500.0 plane 30.0");
    EXPECT_EQ(fixture->lua("return string.format('%.2f %.2f', audio.distanceGain(10, 'world'), audio.distanceGain(800, 'plane'))"), "0.50 0.50");
    EXPECT_EQ(fixture->lua("local plain = audio.play(hit) return tostring(plain.spatialMix) .. ' ' .. tostring(plain.emitter)"), "nil nil");
    EXPECT_EQ(fixture->lua("local emitters = audio.emitters() local last = emitters[#emitters] return emitters[1].space .. ' ' .. last.space .. ' ' .. last.position.y"), "world plane 40.0");

    EXPECT_NE(fixture->lua("audio.play(hit, {x = 1, position = {0, 0, 0}})").find("A voice takes \"x\" and \"y\" on the plane of a 2D scene or \"position\", not both."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.play(hit, {cone = {}})").find("The options \"velocity\", \"direction\", \"cone\" and \"falloff\" need the place of the voice in \"x\" and \"y\" or in \"position\"."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.play(hit, {position = {0, 0, 0}, cone = {inner = 1}})").find("Unknown option \"inner\"."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {spot = 1}").find("Unknown option \"spot\"."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {space = 'world', direction = {0, 0, 0}}").find("The direction of an audio emitter must be finite and not zero."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {space = 'world', cone = {innerAngle = 3, outerAngle = 2}}").find("The cone of an audio emitter needs angles of 0 <= inner <= outer <= a full turn in radians and outer gains from 0 to 1."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {space = 'world', cone = {outerHighGain = 2}}").find("outer gains from 0 to 1."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.setSpatialization({space = 'world', airAbsorption = -1})").find("The audio rolloff, Doppler factor and air absorption cannot be negative."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {space = 'volume'}").find("space"), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {}").find("The emitter of a voice needs a \"position\", whose type tells its space, or the option \"space\", \"plane\" for a 2D scene or \"world\" for a 3D scene."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.setSpatialization({minDistance = 5})").find("The function \"audio.setSpatialization\" needs the option \"space\""), std::string::npos);
    EXPECT_NE(fixture->lua("audio.addZone({bus = 'music'})").find("An audio zone needs a \"center\", whose type tells its space, or the option \"space\""), std::string::npos);
    EXPECT_NE(fixture->lua("audio.spatialization()").find("bad argument #1"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.distanceGain(10)").find("bad argument #2"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.spatialization('volume')").find("volume"), std::string::npos);
    EXPECT_NE(fixture->lua("audio.setSpatialization({space = 'world', speedOfSound = 0})").find("The audio pan distance and speed of sound must be positive."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.position = m.vec3(0, 0, 0 / 0)").find("Audio needs a finite position."), std::string::npos);
}

// A place tells the space of a sound by its type, so a script names the space only where no place does.
TEST_F(MixerTest, TakesTheSpaceOfASoundFromTheTypeOfItsPlace) {
    const auto fixture = makeEngine();
    fixture->runLua("voice = audio.play(hit, {loop = true}) function space(position) voice.emitter = {position = position} return voice.emitter.space end");
    EXPECT_EQ(fixture->lua("return space(m.vec2(3, 4)) .. ' ' .. space({3, 4}) .. ' ' .. space({x = 3, y = 4})"), "plane plane plane");
    EXPECT_EQ(fixture->lua("return space(m.vec3(3, 4, 5)) .. ' ' .. space({3, 4, 5}) .. ' ' .. space({x = 3, y = 4, z = 5})"), "world world world");
    EXPECT_EQ(fixture->lua("return audio.play(hit, {position = m.vec2(3, 4)}).emitter.space .. ' ' .. audio.play(hit, {position = m.vec3(3, 4, 5)}).emitter.space"), "plane world");

    // Nothing but the word tells the space of an emitter without a place, and an emitter that a script reads goes back as it is.
    EXPECT_EQ(fixture->lua("voice.emitter = {space = 'plane'} voice.emitter = voice.emitter return voice.emitter.space .. ' ' .. voice.emitter.position.x"), "plane 0.0");

    EXPECT_NE(fixture->lua("voice.emitter = {space = 'plane', position = m.vec3(1, 2, 3)}").find("The emitter of a voice lies in two spaces: its \"space\" tells \"plane\" and its \"position\" tells \"world\"."), std::string::npos);
    EXPECT_NE(fixture->lua("voice.emitter = {space = 'world', position = {1, 2}}").find("its \"space\" tells \"world\" and its \"position\" tells \"plane\"."), std::string::npos);
}

// Voices of one space at one distance each fade by a falloff of their own, whose keys left out come from the space, and only the voice without one follows a change of the space.
TEST_F(MixerTest, FadesAVoiceByAFalloffOfItsOwn) {
    const auto fixture = makeEngine();
    // clang-format off
    fixture->runLua(R"(
        plain = audio.play(hit, {loop = true, position = {10, 0, 0}})
        straight = audio.play(hit, {loop = true, position = {10, 0, 0}, falloff = {model = 'linear', minDistance = 0, maxDistance = 20}})
        close = audio.play(hit, {loop = true, position = {10, 0, 0}})
        local emitter = close.emitter
        emitter.falloff = {minDistance = 5}
        close.emitter = emitter
        function gains() return string.format('%.2f %.2f %.2f', plain.spatialMix.gain, straight.spatialMix.gain, close.spatialMix.gain) end
    )");
    // clang-format on
    EXPECT_EQ(fixture->lua("return gains()"), "0.10 0.50 0.50");
    fixture->runLua("audio.setSpatialization({space = 'world', minDistance = 2})");
    EXPECT_EQ(fixture->lua("return gains()"), "0.20 0.50 0.50");
    EXPECT_EQ(fixture->lua("local own = close.emitter.falloff return table.concat({own.model, own.minDistance, own.maxDistance, own.rolloff}, ' ')"), "inverse 5.0 500.0 1.0");
    EXPECT_NE(fixture->lua("audio.play(hit, {position = {0, 0, 0}, falloff = {minDistance = 5, maxDistance = 3}})").find("Audio attenuation needs 0 <= minimum distance < maximum distance."), std::string::npos);
}

TEST(MixerOutputTest, GuardsTheMasterBusWithALimiterUnlessHaylenJsonTurnsItOff) {
    {
        test::LuaFixture fixture;
        EXPECT_EQ(fixture.lua("local audio = require('haylen.audio') local limiter = audio.busEffects('master')[1] return string.format('%.2f %.2f %.2f ', limiter.threshold, limiter.release, limiter.reduction) .. audio.outputState() .. ' ' .. audio.outputLatency()"), "-1.00 0.10 0.00 unavailable 0.0");
        EXPECT_EQ(fixture.lua("local limiter = require('haylen.audio').newEffect('limiter', {threshold = -6, release = 0.2}) limiter.threshold = -3 return limiter.threshold == -3"), "true");
        EXPECT_NE(fixture.lua("require('haylen.audio').newEffect('limiter', {threshold = 2})").find("A limiter threshold must be from -60 to 0 decibels."), std::string::npos);
        EXPECT_NE(fixture.lua("require('haylen.audio').newEffect('limiter', {knee = 2})").find("Unknown option \"knee\"."), std::string::npos);
    }
    test::LuaFixture plain({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "audio": {"limiter": false, "latency": "low"}})"}});
    EXPECT_EQ(plain.lua("return #require('haylen.audio').busEffects('master')"), "0");
}

TEST(MixerOutputTest, MixesInTheChannelLayoutThatHaylenJsonNames) {
    {
        test::LuaFixture stereo;
        EXPECT_EQ(stereo.lua("local layout = require('haylen.audio').channelLayout() return layout.kind .. ' ' .. table.concat(layout.speakers, ',')"), "stereo frontLeft,frontRight");
    }
    test::LuaFixture surround({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "audio": {"channels": "surround51"}})"}});
    EXPECT_EQ(surround.lua("local audio = require('haylen.audio') local layout = audio.channelLayout() return audio.channels() .. ' ' .. layout.kind .. ' ' .. table.concat(layout.speakers, ',')"), "6 surround51 frontLeft,frontRight,frontCenter,lowFrequency,sideLeft,sideRight");
}

} // namespace haylen::lua::audio
