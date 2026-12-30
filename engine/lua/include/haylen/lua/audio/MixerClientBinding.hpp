// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8d5617b2323a766b805a6e14b75e147f720657c6bc5cf93bf551255bcefb489e`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::audio {

// The client of the service `haylen.audio.Mixer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The mixer of an app, which every sound, video and theme plays through, so a plugin that provides it with a mixer of its own, such as one that mixes through another audio library, keeps every part of the engine and `haylen.audio` playing. The buses `master`, `music`, `sfx`, `ui` and `ambience` exist from the start, and a call with a voice that already ended changes nothing and answers what an ended voice has.
class MixerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.audio.Mixer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 91> methods{{
            {"play", &play}, {"playMusic", &playMusic}, {"getMusic", &getMusic}, {"playStream", &playStream}, {"stopMusic", &stopMusic}, {"stop", &stop}, {"stopAll", &stopAll}, {"pause", &pause}, {"resume", &resume}, {"isPaused", &isPaused}, {"isActive", &isActive}, {"getProcessMode", &getProcessMode}, {"setVolume", &setVolume}, {"getVolume", &getVolume}, {"setPitch", &setPitch}, {"getPitch", &getPitch}, {"setPan", &setPan}, {"getPan", &getPan}, {"setLowFrequencySend", &setLowFrequencySend}, {"getLowFrequencySend", &getLowFrequencySend}, {"setEmitter", &setEmitter}, {"getEmitter", &getEmitter}, {"setPanningModel", &setPanningModel}, {"getPanningModel", &getPanningModel}, {"getSpatialMix", &getSpatialMix}, {"setTime", &setTime}, {"getTime", &getTime}, {"addEffect", &addEffect}, {"removeEffect", &removeEffect}, {"listEffects", &listEffects}, {"setOcclusion", &setOcclusion}, {"getOcclusion", &getOcclusion}, {"setSend", &setSend}, {"getSend", &getSend}, {"setVoiceBus", &setVoiceBus}, {"getVoiceBus", &getVoiceBus}, {"addZone", &addZone}, {"setZone", &setZone}, {"getZone", &getZone}, {"removeZone", &removeZone}, {"setLimit", &setLimit}, {"getLimit", &getLimit}, {"seedVariation", &seedVariation}, {"getVoiceCount", &getVoiceCount}, {"isPlaying", &isPlaying}, {"pauseAll", &pauseAll}, {"resumeAll", &resumeAll}, {"setHoldingPlays", &setHoldingPlays}, {"isHoldingPlays", &isHoldingPlays}, {"addBus", &addBus}, {"removeBus", &removeBus}, {"findBus", &findBus}, {"getBusName", &getBusName}, {"readBuses", &readBuses}, {"readEmitters", &readEmitters}, {"setBusVolume", &setBusVolume}, {"getBusVolume", &getBusVolume}, {"muteBus", &muteBus}, {"unmuteBus", &unmuteBus}, {"isBusMuted", &isBusMuted}, {"setBusSession", &setBusSession}, {"getBusSession", &getBusSession}, {"isHoldingSession", &isHoldingSession}, {"setBusProcessMode", &setBusProcessMode}, {"getBusProcessMode", &getBusProcessMode}, {"setBusPanningModel", &setBusPanningModel}, {"getBusPanningModel", &getBusPanningModel}, {"addBusEffect", &addBusEffect}, {"removeBusEffect", &removeBusEffect}, {"listBusEffects", &listBusEffects}, {"setListener", &setListener}, {"getListener", &getListener}, {"shiftOrigin", &shiftOrigin}, {"setSpatialization", &setSpatialization}, {"getSpatialization", &getSpatialization}, {"setSpatializer", &setSpatializer}, {"setHrtfSet", &setHrtfSet}, {"getHrtfSet", &getHrtfSet}, {"getHeadphones", &getHeadphones}, {"getFormat", &getFormat}, {"getSpeaker", &getSpeaker}, {"hasDevice", &hasDevice}, {"isOutputAvailable", &isOutputAvailable}, {"isOutputOpening", &isOutputOpening}, {"getOutputState", &getOutputState}, {"getOutputLatency", &getOutputLatency}, {"isOutputMuted", &isOutputMuted}, {"isInterrupted", &isInterrupted}, {"restartOutput", &restartOutput}, {"openTap", &openTap}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int play(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto sound = readAudioSoundObject(L, 2);
            const auto options = readAudioMixerPlayOptions(L, 3, storage);
            const auto result = client.play(sound, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int playMusic(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto sound = readAudioSoundObject(L, 2);
            const auto options = readAudioMixerMusicOptions(L, 3);
            const auto result = client.playMusic(sound, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getMusic(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getMusic();
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.audio.Sound");
            return 1;
        });
        // clang-format on
    }

    static int playStream(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stream = readAudioSoundStreamObject(L, 2);
            const auto options = readAudioMixerPlayOptions(L, 3, storage);
            haylen::lua::ContractValues::handOver(L, 2, {}, "\"haylen.audio.Mixer\", which took it in \"playStream\"");
            const auto result = client.playStream(stream, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int stopMusic(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto fadeOut = haylen::lua::Stack::read<float>(L, 2);
            client.stopMusic(fadeOut);
            return 0;
        });
        // clang-format on
    }

    static int stop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto fadeOut = haylen::lua::Stack::read<float>(L, 3);
            client.stop(voice, fadeOut);
            return 0;
        });
        // clang-format on
    }

    static int stopAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto fadeOut = haylen::lua::Stack::read<float>(L, 2);
            client.stopAll(fadeOut);
            return 0;
        });
        // clang-format on
    }

    static int pause(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.pause(voice);
            return 0;
        });
        // clang-format on
    }

    static int resume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.resume(voice);
            return 0;
        });
        // clang-format on
    }

    static int isPaused(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isPaused(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isActive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isActive(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getProcessMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getProcessMode(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setVolume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto volume = haylen::lua::Stack::read<float>(L, 3);
            client.setVolume(voice, volume);
            return 0;
        });
        // clang-format on
    }

    static int getVolume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getVolume(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setPitch(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto pitch = haylen::lua::Stack::read<float>(L, 3);
            client.setPitch(voice, pitch);
            return 0;
        });
        // clang-format on
    }

    static int getPitch(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getPitch(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setPan(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto pan = haylen::lua::Stack::read<float>(L, 3);
            client.setPan(voice, pan);
            return 0;
        });
        // clang-format on
    }

    static int getPan(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getPan(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setLowFrequencySend(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto send = haylen::lua::Stack::read<float>(L, 3);
            client.setLowFrequencySend(voice, send);
            return 0;
        });
        // clang-format on
    }

    static int getLowFrequencySend(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getLowFrequencySend(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setEmitter(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto emitter = readAudioSpatializerEmitter(L, 3);
            client.setEmitter(voice, emitter);
            return 0;
        });
        // clang-format on
    }

    static int getEmitter(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getEmitter(voice);
            pushAudioSpatializerEmitter(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setPanningModel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto model = haylen::lua::Stack::read<haylen::audio::MixerClient::PanningModel>(L, 3);
            client.setPanningModel(voice, model);
            return 0;
        });
        // clang-format on
    }

    static int getPanningModel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getPanningModel(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getSpatialMix(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getSpatialMix(voice);
            pushAudioSpatializerSpatialMix(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setTime(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto seconds = haylen::lua::Stack::read<float>(L, 3);
            client.setTime(voice, seconds);
            return 0;
        });
        // clang-format on
    }

    static int getTime(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getTime(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int addEffect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto effect = readAudioEffectObject(L, 3);
            client.addEffect(voice, effect);
            return 0;
        });
        // clang-format on
    }

    static int removeEffect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto effect = readAudioEffectObject(L, 3);
            client.removeEffect(voice, effect);
            return 0;
        });
        // clang-format on
    }

    static int listEffects(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto effects = haylen::lua::ContractValues::readSink(L, 3, &pushCAudioMixerEffectEntry, storage);
            client.listEffects(voice, effects);
            return 0;
        });
        // clang-format on
    }

    static int setOcclusion(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto occlusion = readAudioMixerOcclusion(L, 3);
            client.setOcclusion(voice, occlusion);
            return 0;
        });
        // clang-format on
    }

    static int getOcclusion(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getOcclusion(voice);
            pushAudioMixerOcclusion(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setSend(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 3);
            const auto level = haylen::lua::Stack::read<float>(L, 4);
            client.setSend(voice, bus, level);
            return 0;
        });
        // clang-format on
    }

    static int getSend(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 3);
            const auto result = client.getSend(voice, bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setVoiceBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 3);
            client.setVoiceBus(voice, bus);
            return 0;
        });
        // clang-format on
    }

    static int getVoiceBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto voice = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getVoiceBus(voice);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int addZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto zone = readAudioMixerZone(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.addZone(zone, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto zone = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto value = readAudioMixerZone(L, 3);
            client.setZone(zone, value);
            return 0;
        });
        // clang-format on
    }

    static int getZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto zone = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getZone(zone);
            pushAudioMixerZone(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto zone = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeZone(zone);
            return 0;
        });
        // clang-format on
    }

    static int setLimit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto sound = readAudioSoundObject(L, 2);
            const auto limit = readAudioMixerLimit(L, 3);
            client.setLimit(sound, limit);
            return 0;
        });
        // clang-format on
    }

    static int getLimit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto sound = readAudioSoundObject(L, 2);
            const auto result = client.getLimit(sound);
            pushAudioMixerLimit(L, result);
            return 1;
        });
        // clang-format on
    }

    static int seedVariation(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto seed = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.seedVariation(seed);
            return 0;
        });
        // clang-format on
    }

    static int getVoiceCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getVoiceCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isPlaying(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isPlaying();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int pauseAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.pauseAll();
            return 0;
        });
        // clang-format on
    }

    static int resumeAll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.resumeAll();
            return 0;
        });
        // clang-format on
    }

    static int setHoldingPlays(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto holding = haylen::lua::Stack::read<bool>(L, 2);
            client.setHoldingPlays(holding);
            return 0;
        });
        // clang-format on
    }

    static int isHoldingPlays(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isHoldingPlays();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int addBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readAudioMixerBusOptions(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.addBus(options, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeBus(bus);
            return 0;
        });
        // clang-format on
    }

    static int findBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.findBus(name);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBusName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getBusName(bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int readBuses(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto buses = haylen::lua::ContractValues::readSink(L, 2, &pushCAudioMixerBusStats, storage);
            client.readBuses(buses);
            return 0;
        });
        // clang-format on
    }

    static int readEmitters(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto emitters = haylen::lua::ContractValues::readSink(L, 2, &pushCAudioSpatializerEmitter, storage);
            client.readEmitters(emitters);
            return 0;
        });
        // clang-format on
    }

    static int setBusVolume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto volume = haylen::lua::Stack::read<float>(L, 3);
            const auto fadeSeconds = haylen::lua::Stack::read<float>(L, 4);
            client.setBusVolume(bus, volume, fadeSeconds);
            return 0;
        });
        // clang-format on
    }

    static int getBusVolume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getBusVolume(bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int muteBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.muteBus(bus);
            return 0;
        });
        // clang-format on
    }

    static int unmuteBus(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.unmuteBus(bus);
            return 0;
        });
        // clang-format on
    }

    static int isBusMuted(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isBusMuted(bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setBusSession(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto session = haylen::lua::Stack::read<haylen::audio::MixerClient::BusSession>(L, 3);
            client.setBusSession(bus, session);
            return 0;
        });
        // clang-format on
    }

    static int getBusSession(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getBusSession(bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isHoldingSession(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isHoldingSession();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setBusProcessMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto mode = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, 3);
            client.setBusProcessMode(bus, mode);
            return 0;
        });
        // clang-format on
    }

    static int getBusProcessMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getBusProcessMode(bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setBusPanningModel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto model = haylen::lua::Stack::read<haylen::audio::MixerClient::PanningModel>(L, 3);
            client.setBusPanningModel(bus, model);
            return 0;
        });
        // clang-format on
    }

    static int getBusPanningModel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getBusPanningModel(bus);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int addBusEffect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto effect = readAudioEffectObject(L, 3);
            client.addBusEffect(bus, effect);
            return 0;
        });
        // clang-format on
    }

    static int removeBusEffect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto effect = readAudioEffectObject(L, 3);
            client.removeBusEffect(bus, effect);
            return 0;
        });
        // clang-format on
    }

    static int listBusEffects(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto bus = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto effects = haylen::lua::ContractValues::readSink(L, 3, &pushCAudioMixerEffectEntry, storage);
            client.listBusEffects(bus, effects);
            return 0;
        });
        // clang-format on
    }

    static int setListener(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto listener = readAudioSpatializerListener(L, 2);
            client.setListener(listener);
            return 0;
        });
        // clang-format on
    }

    static int getListener(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getListener();
            pushAudioSpatializerListener(L, result);
            return 1;
        });
        // clang-format on
    }

    static int shiftOrigin(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto offset = haylen::lua::Stack::read<haylen::math::DVec3>(L, 2);
            client.shiftOrigin(offset);
            return 0;
        });
        // clang-format on
    }

    static int setSpatialization(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto space = haylen::lua::Stack::read<haylen::audio::SpatializerClient::Space>(L, 2);
            const auto settings = readAudioSpatializerSpatialization(L, 3);
            client.setSpatialization(space, settings);
            return 0;
        });
        // clang-format on
    }

    static int getSpatialization(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto space = haylen::lua::Stack::read<haylen::audio::SpatializerClient::Space>(L, 2);
            const auto result = client.getSpatialization(space);
            pushAudioSpatializerSpatialization(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setSpatializer(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto spatializer = readAudioSpatializerObject(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            client.setSpatializer(spatializer, owner);
            return 0;
        });
        // clang-format on
    }

    static int setHrtfSet(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto data = haylen::lua::ContractValues::readBytes(L, 2, storage);
            client.setHrtfSet(data);
            return 0;
        });
        // clang-format on
    }

    static int getHrtfSet(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getHrtfSet();
            haylen::lua::ContractValues::pushBytes(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getHeadphones(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getHeadphones();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getFormat(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFormat();
            pushAudioMixerFormat(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getSpeaker(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto channel = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getSpeaker(channel);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int hasDevice(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.hasDevice();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isOutputAvailable(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isOutputAvailable();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isOutputOpening(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isOutputOpening();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getOutputState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getOutputState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getOutputLatency(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getOutputLatency();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isOutputMuted(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isOutputMuted();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isInterrupted(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isInterrupted();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int restartOutput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.restartOutput();
            return 0;
        });
        // clang-format on
    }

    static int openTap(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::audio::MixerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readAudioMixerTapOptions(L, 2);
            const auto result = client.openTap(options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.audio.Tap");
            return 1;
        });
        // clang-format on
    }

    static void pushAudioMixerBusStats(lua_State* L, const haylen::audio::MixerClient::BusStats& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.bus);
        lua_setfield(L, -2, "bus");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.voices);
        lua_setfield(L, -2, "voices");
        haylen::lua::Stack::push(L, value.playing);
        lua_setfield(L, -2, "playing");
        haylen::lua::Stack::push(L, value.paused);
        lua_setfield(L, -2, "paused");
        haylen::lua::Stack::push(L, value.processing);
        lua_setfield(L, -2, "processing");
    }

    static void pushAudioMixerEffectEntry(lua_State* L, const haylen::audio::MixerClient::EffectEntry& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::ContractValues::pushObject(L, value.effect.getObject(), "haylen.audio.Effect");
        lua_setfield(L, -2, "effect");
    }

    static void pushAudioMixerFormat(lua_State* L, const haylen::audio::MixerClient::Format& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.sampleRate);
        lua_setfield(L, -2, "sampleRate");
        haylen::lua::Stack::push(L, value.channels);
        lua_setfield(L, -2, "channels");
    }

    static void pushAudioMixerLimit(lua_State* L, const haylen::audio::MixerClient::Limit& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.voices);
        lua_setfield(L, -2, "voices");
        haylen::lua::Stack::push(L, value.cooldown);
        lua_setfield(L, -2, "cooldown");
        haylen::lua::Stack::push(L, value.steal);
        lua_setfield(L, -2, "steal");
    }

    static void pushAudioMixerOcclusion(lua_State* L, const haylen::audio::MixerClient::Occlusion& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.direct);
        lua_setfield(L, -2, "direct");
        haylen::lua::Stack::push(L, value.reverb);
        lua_setfield(L, -2, "reverb");
    }

    static void pushAudioMixerZone(lua_State* L, const haylen::audio::MixerClient::Zone& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.space);
        lua_setfield(L, -2, "space");
        haylen::lua::Stack::push(L, value.shape);
        lua_setfield(L, -2, "shape");
        haylen::lua::Stack::push(L, value.center);
        lua_setfield(L, -2, "center");
        haylen::lua::Stack::push(L, value.halfExtents);
        lua_setfield(L, -2, "halfExtents");
        haylen::lua::Stack::push(L, value.radius);
        lua_setfield(L, -2, "radius");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
        haylen::lua::Stack::push(L, value.blend);
        lua_setfield(L, -2, "blend");
        haylen::lua::Stack::push(L, value.bus);
        lua_setfield(L, -2, "bus");
        haylen::lua::Stack::push(L, value.reverbBus);
        lua_setfield(L, -2, "reverbBus");
        haylen::lua::Stack::push(L, value.send);
        lua_setfield(L, -2, "send");
        haylen::lua::Stack::push(L, value.priority);
        lua_setfield(L, -2, "priority");
    }

    static void pushAudioSpatializerCone(lua_State* L, const haylen::audio::SpatializerClient::Cone& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.innerAngle);
        lua_setfield(L, -2, "innerAngle");
        haylen::lua::Stack::push(L, value.outerAngle);
        lua_setfield(L, -2, "outerAngle");
        haylen::lua::Stack::push(L, value.outerGain);
        lua_setfield(L, -2, "outerGain");
        haylen::lua::Stack::push(L, value.outerHighGain);
        lua_setfield(L, -2, "outerHighGain");
    }

    static void pushAudioSpatializerEmitter(lua_State* L, const haylen::audio::SpatializerClient::Emitter& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.space);
        lua_setfield(L, -2, "space");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.measuresVelocity);
        lua_setfield(L, -2, "measuresVelocity");
        haylen::lua::Stack::push(L, value.velocity);
        lua_setfield(L, -2, "velocity");
        haylen::lua::Stack::push(L, value.direction);
        lua_setfield(L, -2, "direction");
        pushAudioSpatializerCone(L, value.cone);
        lua_setfield(L, -2, "cone");
        haylen::lua::Stack::push(L, value.ownFalloff);
        lua_setfield(L, -2, "ownFalloff");
        pushAudioSpatializerFalloff(L, value.falloff);
        lua_setfield(L, -2, "falloff");
    }

    static void pushAudioSpatializerFalloff(lua_State* L, const haylen::audio::SpatializerClient::Falloff& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.model);
        lua_setfield(L, -2, "model");
        haylen::lua::Stack::push(L, value.minDistance);
        lua_setfield(L, -2, "minDistance");
        haylen::lua::Stack::push(L, value.maxDistance);
        lua_setfield(L, -2, "maxDistance");
        haylen::lua::Stack::push(L, value.rolloff);
        lua_setfield(L, -2, "rolloff");
    }

    static void pushAudioSpatializerListener(lua_State* L, const haylen::audio::SpatializerClient::Listener& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.forward);
        lua_setfield(L, -2, "forward");
        haylen::lua::Stack::push(L, value.up);
        lua_setfield(L, -2, "up");
        haylen::lua::Stack::push(L, value.velocity);
        lua_setfield(L, -2, "velocity");
    }

    static void pushAudioSpatializerSpatialMix(lua_State* L, const haylen::audio::SpatializerClient::SpatialMix& value) {
        lua_createtable(L, 0, 9);
        haylen::lua::Stack::push(L, value.gain);
        lua_setfield(L, -2, "gain");
        haylen::lua::Stack::push(L, value.pan);
        lua_setfield(L, -2, "pan");
        haylen::lua::Stack::push(L, value.pitch);
        lua_setfield(L, -2, "pitch");
        haylen::lua::Stack::push(L, value.highGain);
        lua_setfield(L, -2, "highGain");
        haylen::lua::Stack::push(L, value.azimuth);
        lua_setfield(L, -2, "azimuth");
        haylen::lua::Stack::push(L, value.spread);
        lua_setfield(L, -2, "spread");
        haylen::lua::Stack::push(L, value.elevation);
        lua_setfield(L, -2, "elevation");
        haylen::lua::Stack::push(L, value.distance);
        lua_setfield(L, -2, "distance");
        haylen::lua::Stack::push(L, value.farEarGain);
        lua_setfield(L, -2, "farEarGain");
    }

    static void pushAudioSpatializerSpatialization(lua_State* L, const haylen::audio::SpatializerClient::Spatialization& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.model);
        lua_setfield(L, -2, "model");
        haylen::lua::Stack::push(L, value.minDistance);
        lua_setfield(L, -2, "minDistance");
        haylen::lua::Stack::push(L, value.maxDistance);
        lua_setfield(L, -2, "maxDistance");
        haylen::lua::Stack::push(L, value.rolloff);
        lua_setfield(L, -2, "rolloff");
        haylen::lua::Stack::push(L, value.panDistance);
        lua_setfield(L, -2, "panDistance");
        haylen::lua::Stack::push(L, value.doppler);
        lua_setfield(L, -2, "doppler");
        haylen::lua::Stack::push(L, value.speedOfSound);
        lua_setfield(L, -2, "speedOfSound");
        haylen::lua::Stack::push(L, value.airAbsorption);
        lua_setfield(L, -2, "airAbsorption");
    }

    static void pushCAudioMixerBusStats(lua_State* L, const void* value) {
        pushAudioMixerBusStats(L, haylen::core::ContractStruct::read<haylen::audio::MixerClient::BusStats>(value));
    }

    static void pushCAudioMixerEffectEntry(lua_State* L, const void* value) {
        pushAudioMixerEffectEntry(L, haylen::core::ContractStruct::read<haylen::audio::MixerClient::EffectEntry>(value));
    }

    static void pushCAudioSpatializerEmitter(lua_State* L, const void* value) {
        pushAudioSpatializerEmitter(L, haylen::core::ContractStruct::read<haylen::audio::SpatializerClient::Emitter>(value));
    }

    [[nodiscard]] static std::span<const HaylenObject> readAudioEffectList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenObject> items = storage.makeItems<HaylenObject>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = readAudioEffectObject(L, -1).getObject(); });
        }
        return items;
    }

    [[nodiscard]] static haylen::audio::EffectClient readAudioEffectObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.Effect", object)) {
            return haylen::audio::EffectClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.Effect", "The interface \"haylen.audio.Effect\" has the function \"process\", which runs on the realtime thread of the audio, while Lua runs only on the frame thread, so scripts cannot implement it. Implement it in the engine part of the plugin.");
        return haylen::audio::EffectClient();
    }

    [[nodiscard]] static haylen::audio::MixerClient::BusOptions readAudioMixerBusOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::BusOptions result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::MixerClient::Limit readAudioMixerLimit(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::Limit result;
        haylen::lua::ContractValues::readField(L, table, "voices", [&] { result.voices = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "cooldown", [&] { result.cooldown = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "steal", [&] { result.steal = haylen::lua::Stack::read<haylen::audio::MixerClient::Steal>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::MixerClient::MusicOptions readAudioMixerMusicOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::MusicOptions result;
        haylen::lua::ContractValues::readField(L, table, "bus", [&] { result.bus = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "volume", [&] { result.volume = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fade", [&] { result.fade = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loop", [&] { result.loop = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "startAt", [&] { result.startAt = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loopStart", [&] { result.loopStart = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loopEnd", [&] { result.loopEnd = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::MixerClient::Occlusion readAudioMixerOcclusion(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::Occlusion result;
        haylen::lua::ContractValues::readField(L, table, "direct", [&] { result.direct = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reverb", [&] { result.reverb = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::MixerClient::PlayOptions readAudioMixerPlayOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::PlayOptions result;
        haylen::lua::ContractValues::readField(L, table, "bus", [&] { result.bus = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "volume", [&] { result.volume = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pitch", [&] { result.pitch = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pitchVariation", [&] { result.pitchVariation = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pan", [&] { result.pan = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "lowFrequencySend", [&] { result.lowFrequencySend = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loop", [&] { result.loop = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fadeIn", [&] { result.fadeIn = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "startAt", [&] { result.startAt = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "positional", [&] { result.positional = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "emitter", [&] { result.emitter = readAudioSpatializerEmitter(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "processMode", [&] { result.processMode = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "effects", [&] { result.effects = readAudioEffectList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "priority", [&] { result.priority = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loopStart", [&] { result.loopStart = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "loopEnd", [&] { result.loopEnd = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "panningModel", [&] { result.panningModel = haylen::lua::Stack::read<haylen::audio::MixerClient::PanningModel>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::MixerClient::TapOptions readAudioMixerTapOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::TapOptions result;
        haylen::lua::ContractValues::readField(L, table, "capacityFrames", [&] { result.capacityFrames = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bus", [&] { result.bus = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::MixerClient::Zone readAudioMixerZone(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::MixerClient::Zone result;
        haylen::lua::ContractValues::readField(L, table, "space", [&] { result.space = haylen::lua::Stack::read<haylen::audio::SpatializerClient::Space>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "shape", [&] { result.shape = haylen::lua::Stack::read<haylen::audio::MixerClient::ZoneShape>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "center", [&] { result.center = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "halfExtents", [&] { result.halfExtents = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "radius", [&] { result.radius = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rotation", [&] { result.rotation = haylen::lua::Stack::read<haylen::math::Quat>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "blend", [&] { result.blend = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "bus", [&] { result.bus = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reverbBus", [&] { result.reverbBus = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "send", [&] { result.send = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "priority", [&] { result.priority = haylen::lua::Stack::read<std::int32_t>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::SoundClient readAudioSoundObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.Sound", object)) {
            return haylen::audio::SoundClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.Sound", "The interface \"haylen.audio.Sound\" has the function \"getInfo\", which any thread may call, while Lua runs only on the frame thread, so scripts cannot implement it. Implement it in the engine part of the plugin.");
        return haylen::audio::SoundClient();
    }

    [[nodiscard]] static haylen::audio::SoundStreamClient readAudioSoundStreamObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.SoundStream", object)) {
            return haylen::audio::SoundStreamClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.SoundStream", "Scripts call the objects of the interface \"haylen.audio.SoundStream\" and implement none. Streams decode on the threads of the workers, where Lua never runs, and scripts play sounds through `haylen.audio`. Implement it in the engine part of the plugin.");
        return haylen::audio::SoundStreamClient();
    }

    [[nodiscard]] static haylen::audio::SpatializerClient::Cone readAudioSpatializerCone(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SpatializerClient::Cone result;
        haylen::lua::ContractValues::readField(L, table, "innerAngle", [&] { result.innerAngle = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "outerAngle", [&] { result.outerAngle = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "outerGain", [&] { result.outerGain = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "outerHighGain", [&] { result.outerHighGain = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::SpatializerClient::Emitter readAudioSpatializerEmitter(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SpatializerClient::Emitter result;
        haylen::lua::ContractValues::readField(L, table, "space", [&] { result.space = haylen::lua::Stack::read<haylen::audio::SpatializerClient::Space>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "measuresVelocity", [&] { result.measuresVelocity = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "velocity", [&] { result.velocity = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "direction", [&] { result.direction = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "cone", [&] { result.cone = readAudioSpatializerCone(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "ownFalloff", [&] { result.ownFalloff = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "falloff", [&] { result.falloff = readAudioSpatializerFalloff(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::SpatializerClient::Falloff readAudioSpatializerFalloff(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SpatializerClient::Falloff result;
        haylen::lua::ContractValues::readField(L, table, "model", [&] { result.model = haylen::lua::Stack::read<haylen::audio::SpatializerClient::DistanceModel>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minDistance", [&] { result.minDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxDistance", [&] { result.maxDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rolloff", [&] { result.rolloff = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::SpatializerClient::Listener readAudioSpatializerListener(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SpatializerClient::Listener result;
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "forward", [&] { result.forward = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "up", [&] { result.up = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "velocity", [&] { result.velocity = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::audio::SpatializerClient readAudioSpatializerObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.audio.Spatializer", object)) {
            return haylen::audio::SpatializerClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.audio.Spatializer", "The interface \"haylen.audio.Spatializer\" stays out of Lua. The mixer asks the spatializer for every positional voice in every update, which a call across the Lua boundary for each voice would make the hottest path of the audio, so scripts choose the settings of the built-in one through `haylen.audio`. Implement it in the engine part of the plugin.");
        return haylen::audio::SpatializerClient();
    }

    [[nodiscard]] static haylen::audio::SpatializerClient::Spatialization readAudioSpatializerSpatialization(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::audio::SpatializerClient::Spatialization result;
        haylen::lua::ContractValues::readField(L, table, "model", [&] { result.model = haylen::lua::Stack::read<haylen::audio::SpatializerClient::DistanceModel>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "minDistance", [&] { result.minDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "maxDistance", [&] { result.maxDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rolloff", [&] { result.rolloff = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "panDistance", [&] { result.panDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "doppler", [&] { result.doppler = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "speedOfSound", [&] { result.speedOfSound = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "airAbsorption", [&] { result.airAbsorption = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::audio
