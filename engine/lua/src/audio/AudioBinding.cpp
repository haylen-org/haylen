#include "audio/AudioBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "audio/AudioStreamBinding.hpp"
#include "audio/BusConverter.hpp"
#include "audio/CaptureBinding.hpp"
#include "audio/EffectBinding.hpp"
#include "audio/HrtfSetBinding.hpp"
#include "audio/SessionBinding.hpp"
#include "audio/TapBinding.hpp"
#include "audio/ZoneBinding.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/audio/Waveform.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/net/RemoteFiles.hpp"
#include "haylen/net/RemoteFilesPlugin.hpp"

namespace haylen::lua::audio {

haylen::audio::Mixer& AudioBinding::getMixer(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::audio::Audio>().getMixer();
}

// What a script tells the mixer to do goes through the service of the contract, so a plugin that provides the mixer of the app hears it.
haylen::audio::MixerClient AudioBinding::getClient(lua_State* L) {
    static const HaylenName name = haylen::core::Names::intern(haylen::audio::MixerClient::kName);
    return haylen::audio::MixerClient(lua::Runtime::getEngine(L).findObject(name));
}

// The options of a play are read in one pass over the keys the table holds, because sound effects play often.
haylen::audio::Mixer::PlayOptions AudioBinding::readPlayOptions(lua_State* L, int index, std::span<const std::string_view> fields) {
    haylen::audio::Mixer::PlayOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);

    // A voice becomes positional when the options give it a place on the plane of a 2D scene or in the world of a 3D scene.
    std::optional<float> x;
    std::optional<float> y;
    std::optional<haylen::math::Vec3> position;
    std::optional<haylen::math::Vec3> velocity;
    std::optional<haylen::math::Vec3> direction;
    std::optional<haylen::audio::Emitter::Cone> cone;
    // clang-format off
    lua::Table::readFields(L, index, fields, {}, [L, &options, &x, &y, &position, &velocity, &direction, &cone](std::string_view key) {
        if (key == "bus") {
            lua::Table::readValue(L, key, options.bus);
        } else if (key == "volume") {
            lua::Table::readValue(L, key, options.volume);
        } else if (key == "pitch") {
            lua::Table::readValue(L, key, options.pitch);
        } else if (key == "pitchVariation") {
            lua::Table::readValue(L, key, options.pitchVariation);
        } else if (key == "pan") {
            lua::Table::readValue(L, key, options.pan);
        } else if (key == "lowFrequencySend") {
            lua::Table::readValue(L, key, options.lowFrequencySend);
        } else if (key == "loop") {
            lua::Table::readValue(L, key, options.loop);
        } else if (key == "fadeIn") {
            lua::Table::readValue(L, key, options.fadeIn);
        } else if (key == "startAt") {
            lua::Table::readValue(L, key, options.startAt);
        } else if (key == "processMode") {
            lua::Table::readValue(L, key, options.processMode);
        } else if (key == "panningModel") {
            lua::Table::readValue(L, key, options.panningModel);
        } else if (key == "effects") {
            options.effects = EffectBinding::readChain(L, -1, "The option \"effects\" must be a list of audio effects and descriptions of them.");
        } else if (key == "priority") {
            int priority = 0;
            lua::Table::readValue(L, key, priority);
            if (priority < 0 || priority > 255) {
                luaL_error(L, "The priority of a voice runs from 0 to 255.");
            }

            options.priority = static_cast<std::uint8_t>(priority);
        } else if (key == "loopStart") {
            lua::Table::readValue(L, key, options.loopStart);
        } else if (key == "loopEnd") {
            lua::Table::readValue(L, key, options.loopEnd.emplace());
        } else if (key == "x") {
            lua::Table::readValue(L, key, x.emplace());
        } else if (key == "y") {
            lua::Table::readValue(L, key, y.emplace());
        } else if (key == "position") {
            lua::Table::readValue(L, key, position.emplace());
        } else if (key == "velocity") {
            lua::Table::readValue(L, key, velocity.emplace());
        } else if (key == "direction") {
            lua::Table::readValue(L, key, direction.emplace());
        } else if (key == "cone") {
            cone = readCone(L);
        }
    });
    // clang-format on
    const bool plane = x || y;
    if (plane && position) {
        luaL_error(L, "A voice takes \"x\" and \"y\" on the plane of a 2D scene or \"position\" in a 3D world, not both.");
    }

    if (!plane && !position) {
        if (velocity || direction || cone) {
            luaL_error(L, "The options \"velocity\", \"direction\" and \"cone\" need the place of the voice in \"x\" and \"y\" or in \"position\".");
        }

        return options;
    }

    haylen::audio::Emitter placed = plane ? haylen::audio::Emitter::onPlane({x.value_or(0.0F), y.value_or(0.0F)}) : haylen::audio::Emitter{.position = *position};
    placed.velocity = velocity;
    placed.direction = direction.value_or(placed.direction);
    placed.cone = cone.value_or(placed.cone);
    options.emitter = placed;
    return options;
}

haylen::audio::Emitter::Cone AudioBinding::readCone(lua_State* L) {
    lua::Table::requireType(L, "cone", LUA_TTABLE);
    const int table = lua_gettop(L);
    const lua::Options fields(L, table, {kConeFields});
    haylen::audio::Emitter::Cone cone;
    fields.read("innerAngle", cone.innerAngle);
    fields.read("outerAngle", cone.outerAngle);
    fields.read("outerGain", cone.outerGain);
    fields.read("outerHighGain", cone.outerHighGain);
    return cone;
}

// Reads `{space, position, velocity, direction, cone}`, whose keys it leaves out take the defaults of an emitter in the world, whose velocity the mixer measures.
haylen::audio::Emitter AudioBinding::readEmitter(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kEmitterFields});
    haylen::audio::Emitter value;
    fields.read("space", value.space);
    fields.read("position", value.position);
    fields.read("velocity", value.velocity);
    fields.read("direction", value.direction);

    lua_getfield(L, index, "cone");
    if (!lua_isnil(L, -1)) {
        value.cone = readCone(L);
    }

    lua_pop(L, 1);
    return value;
}

void AudioBinding::pushEmitter(lua_State* L, const haylen::audio::Emitter& value) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, value.space);
    lua_setfield(L, -2, "space");
    lua::Stack::push(L, value.position);
    lua_setfield(L, -2, "position");
    if (value.velocity) {
        lua::Stack::push(L, *value.velocity);
        lua_setfield(L, -2, "velocity");
    }

    lua::Stack::push(L, value.direction);
    lua_setfield(L, -2, "direction");
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, value.cone.innerAngle);
    lua_setfield(L, -2, "innerAngle");
    lua::Stack::push(L, value.cone.outerAngle);
    lua_setfield(L, -2, "outerAngle");
    lua::Stack::push(L, value.cone.outerGain);
    lua_setfield(L, -2, "outerGain");
    lua::Stack::push(L, value.cone.outerHighGain);
    lua_setfield(L, -2, "outerHighGain");
    lua_setfield(L, -2, "cone");
}

haylen::audio::Emitter::Space AudioBinding::readSpace(lua_State* L, int index) {
    return lua_isnoneornil(L, index) ? haylen::audio::Emitter::Space::Plane : lua::Stack::read<haylen::audio::Emitter::Space>(L, index);
}

void AudioBinding::pushEffects(lua_State* L, const std::vector<std::shared_ptr<haylen::audio::Effect>>& effects) {
    lua_createtable(L, static_cast<int>(effects.size()), 0);
    lua_Integer position = 1;
    for (const std::shared_ptr<haylen::audio::Effect>& effect : effects) {
        EffectBinding::push(L, effect);
        lua_rawseti(L, -2, position++);
    }
}

template <typename Sample> std::vector<Sample> AudioBinding::readSamples(std::string_view bytes) {
    if (bytes.size() % sizeof(Sample) != 0) {
        throw std::invalid_argument(std::format("Samples of this format take {} bytes each, which {} bytes do not fill.", sizeof(Sample), bytes.size()));
    }

    std::vector<Sample> samples(bytes.size() / sizeof(Sample));
    std::memcpy(samples.data(), bytes.data(), bytes.size());
    return samples;
}

// Makes a sound from bytes with `newSound(bytes, options)`, a string or a data view: a WAV, Ogg Vorbis, MP3 or FLAC file, decoded unless `{stream = true}`, or raw samples with `{format = 'float32' or 'int16', sampleRate, channels}`.
int AudioBinding::newSound(lua_State* L) {
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 1);
    bool stream = false;
    std::optional<SampleFormat> format;
    std::uint32_t sampleRate = 0;
    std::uint32_t channels = 0;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kSoundFields});
        fields.read("stream", stream);
        fields.read("format", format);
        fields.read("sampleRate", sampleRate);
        fields.read("channels", channels);
    }

    if (!format) {
        if (sampleRate != 0 || channels != 0) {
            throw std::invalid_argument("Only raw samples take a sample rate and channels, together with their format.");
        }

        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
        auto file = std::make_shared<const std::vector<std::uint8_t>>(first, first + bytes.size());
        auto reader = std::make_shared<haylen::io::MemoryReader>(std::move(file));
        const auto& decoders = lua::Runtime::getEngine(L).getService<haylen::audio::Decoders>();
        lua::Stack::push(L, stream ? haylen::audio::Sound::stream(decoders, std::move(reader)) : haylen::audio::Sound::decode(decoders, std::move(reader)));
        return 1;
    }

    if (stream) {
        throw std::invalid_argument("Raw samples are decoded already, so they cannot stream.");
    }

    if (*format == SampleFormat::Float32) {
        lua::Stack::push(L, haylen::audio::Sound::fromSamples(std::span<const float>(readSamples<float>(bytes)), channels, sampleRate));
        return 1;
    }

    lua::Stack::push(L, haylen::audio::Sound::fromSamples(std::span<const std::int16_t>(readSamples<std::int16_t>(bytes)), channels, sampleRate));
    return 1;
}

// Opens the sound on the I/O pool, where the request of the start of the file waits for the server, so the frame thread never waits for the network.
int AudioBinding::openStreamAsync(lua_State* L) {
    const std::string address = luaL_checkstring(L, 1);
    double cacheSize = static_cast<double>(haylen::net::RemoteFile::Options{}.cacheBytes);
    double readAhead = kDefaultReadAhead;
    double timeout = static_cast<double>(haylen::net::RemoteFile::Options{}.timeout.count()) / 1000.0;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kOpenStreamFields, lua::Promise::kTieOptions})) {
        fields->read("cacheSize", cacheSize);
        fields->read("readAhead", readAhead);
        fields->read("timeout", timeout);
    }

    if (!(cacheSize >= 1.0) || cacheSize > 9.0e15 || cacheSize != std::floor(cacheSize)) {
        throw std::invalid_argument("The \"cacheSize\" of a remote sound must be a whole number of bytes.");
    }

    if (!(readAhead > 0.0) || !std::isfinite(readAhead)) {
        throw std::invalid_argument("The \"readAhead\" of a remote sound must be a finite number of seconds above 0.");
    }

    if (!(timeout > 0.0) || timeout > 86400.0) {
        throw std::invalid_argument("The \"timeout\" of a remote sound must be a number of seconds above 0 and up to a day.");
    }

    // The read-ahead in bytes follows the bitrate of the file once it opened, and the smallest one checks the cache now.
    const haylen::net::RemoteFile::Options options{.cacheBytes = static_cast<std::uint64_t>(cacheSize), .readAheadBytes = haylen::net::RemoteFile::kReadyBytes, .timeout = std::chrono::milliseconds(std::llround(timeout * 1000.0))};
    haylen::net::RemoteFiles::requireOptions(options);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const auto* plugin = engine.findService<haylen::net::RemoteFilesPlugin>();
    const std::string refusal = plugin == nullptr ? "The app removed the plugin \"haylen.net.remote-files\", which opens the files of the network." : plugin->getFiles()->getRefusal();
    if (!refusal.empty()) {
        const lua::Promise refused(engine);
        refused.reject(lua::Promise::Failure{.code = "unsupported", .message = refusal, .data = nullptr});
        refused.push(L);
        return 1;
    }

    // An address that is no address of the network raises at once, before the promise exists.
    const std::shared_ptr<haylen::net::RemoteFiles> files = plugin->getFiles();
    const auto& decoders = engine.getService<haylen::audio::Decoders>();
    std::shared_ptr<haylen::net::RemoteFile> file = files->start(address, options);
    const lua::Promise promise(engine);

    // A call that the app gives up closes the file, which ends its requests and the work that reads it.
    promise.tie(L, 2, "audio.openStreamAsync", [file] { file->close("The app gave up the opening of the sound."); });

    // clang-format off
    haylen::net::RemoteFile::run<haylen::audio::Sound>(file, [files, file, &decoders, options, readAhead] { return openRemote(files, file, decoders, options, readAhead); }, [promise](haylen::core::JobSystem::Result<haylen::audio::Sound> result) {
        promise.settle(std::move(result), [](lua_State* main, const haylen::audio::Sound& sound) { lua::Stack::push(main, sound); });
    }, plugin->getLifetime());
    // clang-format on
    promise.push(L);
    return 1;
}

// A file of ranges brings the seconds of the read-ahead that its bitrate gives in bytes, a whole file arrives from its start, and a live source makes a live sound whose voices each open a connection of their own. The work runs again from its start where reads cannot wait and its bytes had not arrived.
haylen::audio::Sound AudioBinding::openRemote(const std::shared_ptr<haylen::net::RemoteFiles>& files, const std::shared_ptr<haylen::net::RemoteFile>& file, const haylen::audio::Decoders& decoders, const haylen::net::RemoteFile::Options& options, double readAhead) {
    file->awaitAnswer();
    const std::string& address = file->getAddress();
    if (file->getKind() == haylen::net::RemoteFile::Kind::Live) {
        return haylen::audio::Sound::live(decoders, file, [files, address, options] { return files->start(address, options); });
    }

    const std::uint64_t size = file->getSize();
    const haylen::net::RemoteFile::Kind kind = file->getKind();
    haylen::audio::Sound sound = haylen::audio::Sound::stream(decoders, file);
    const float duration = sound.getDuration();
    if (kind != haylen::net::RemoteFile::Kind::Ranges || duration <= 0.0F) {
        return sound;
    }

    const auto bytes = static_cast<std::uint64_t>(std::ceil(readAhead * static_cast<double>(size) / static_cast<double>(duration)));
    const std::uint64_t most = options.cacheBytes / 2 - haylen::net::RemoteFile::kBlockBytes;
    if (bytes > most) {
        throw std::invalid_argument(std::format("The read-ahead of {} seconds of \"{}\" takes {} bytes, more than half of its cache of {} bytes. Raise \"cacheSize\" or lower \"readAhead\".", readAhead, address, bytes, options.cacheBytes));
    }

    file->setReadAhead(std::max(bytes, haylen::net::RemoteFile::kReadyBytes));
    return sound;
}

int AudioBinding::play(lua_State* L) {
    lua::Stack::push(L, Voice{getMixer(L).play(lua::Stack::read<haylen::audio::Sound>(L, 1), readPlayOptions(L, 2, kPlayFields))});
    return 1;
}

// Limits a sound with `setLimit(sound, {voices = 4, cooldown = 0.03, steal = 'oldest'})`, where no voices and no cooldown remove the limit.
int AudioBinding::setLimit(lua_State* L) {
    const haylen::audio::Sound sound = lua::Stack::read<haylen::audio::Sound>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kLimitFields});
    haylen::audio::Mixer::Limit limit;
    fields.read("voices", limit.voices);
    fields.read("cooldown", limit.cooldown);
    std::string steal;
    fields.read("steal", steal);
    if (!steal.empty()) {
        const std::optional<haylen::audio::Mixer::Limit::Steal> found = haylen::core::EnumNames<haylen::audio::Mixer::Limit::Steal>::fromName(steal);
        if (!found) {
            return luaL_error(L, "The \"steal\" of a sound limit must be \"oldest\", \"quietest\" or \"none\".");
        }

        limit.steal = *found;
    }

    getMixer(L).setLimit(sound, limit);
    return 0;
}

int AudioBinding::limit(lua_State* L) {
    const std::optional<haylen::audio::Mixer::Limit> found = getMixer(L).getLimit(lua::Stack::read<haylen::audio::Sound>(L, 1));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 3);
    lua_pushinteger(L, static_cast<lua_Integer>(found->voices));
    lua_setfield(L, -2, "voices");
    lua::Stack::push(L, found->cooldown);
    lua_setfield(L, -2, "cooldown");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::audio::Mixer::Limit::Steal>::name(found->steal));
    lua_setfield(L, -2, "steal");
    return 1;
}

int AudioBinding::seedVariation(lua_State* L) {
    getClient(L).seedVariation(lua::Stack::read<std::uint64_t>(L, 1));
    return 0;
}

int AudioBinding::stopAll(lua_State* L) {
    getClient(L).stopAll(lua::Converter<float>::readOr(L, 1, 0.0));
    return 0;
}

int AudioBinding::voiceCount(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getVoiceCount());
    return 1;
}

int AudioBinding::pauseAll(lua_State* L) {
    getClient(L).pauseAll();
    return 0;
}

int AudioBinding::resumeAll(lua_State* L) {
    getClient(L).resumeAll();
    return 0;
}

int AudioBinding::interrupted(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isInterrupted());
    return 1;
}

int AudioBinding::playMusic(lua_State* L) {
    haylen::audio::Mixer::MusicOptions options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kMusicFields});
        fields.read("bus", options.bus);
        fields.read("volume", options.volume);
        fields.read("fade", options.fade);
        fields.read("loop", options.loop);
        fields.read("startAt", options.startAt);
        fields.read("loopStart", options.loopStart);
        fields.read("loopEnd", options.loopEnd);
    }

    lua::Stack::push(L, Voice{getMixer(L).playMusic(lua::Stack::read<haylen::audio::Sound>(L, 1), options)});
    return 1;
}

int AudioBinding::stopMusic(lua_State* L) {
    getClient(L).stopMusic(lua::Converter<float>::readOr(L, 1, 1.0));
    return 0;
}

int AudioBinding::music(lua_State* L) {
    const haylen::audio::Sound current = getMixer(L).getMusic();
    if (!current.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, current);
    return 1;
}

int AudioBinding::addBus(lua_State* L) {
    const haylen::audio::Mixer::BusId parent = lua_isnoneornil(L, 2) ? haylen::audio::Mixer::kMaster : lua::Stack::read<haylen::audio::Mixer::BusId>(L, 2);
    getMixer(L).createBus(lua::Stack::read<std::string>(L, 1), parent);
    return 0;
}

int AudioBinding::setBusVolume(lua_State* L) {
    getMixer(L).setBusVolume(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1), lua::Stack::read<float>(L, 2), lua::Converter<float>::readOr(L, 3, 0.0));
    return 0;
}

int AudioBinding::busVolume(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getBusVolume(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1)));
    return 1;
}

int AudioBinding::setBusMuted(lua_State* L) {
    getMixer(L).setBusMuted(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1), lua::Stack::read<bool>(L, 2));
    return 0;
}

int AudioBinding::busMuted(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isBusMuted(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1)));
    return 1;
}

int AudioBinding::setBusProcessMode(lua_State* L) {
    getMixer(L).setBusProcessMode(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1), lua::Stack::read<haylen::core::ProcessMode>(L, 2));
    return 0;
}

int AudioBinding::busProcessMode(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getBusProcessMode(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1)));
    return 1;
}

int AudioBinding::setBusPanningModel(lua_State* L) {
    getMixer(L).setBusPanningModel(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1), lua::Stack::read<haylen::audio::Mixer::PanningModel>(L, 2));
    return 0;
}

int AudioBinding::busPanningModel(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getBusPanningModel(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1)));
    return 1;
}

int AudioBinding::headphones(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getHeadphones());
    return 1;
}

// Adds an effect with `addBusEffect(bus, effect)`, or every effect of a chain in order with `addBusEffect(bus, list)`, whose entries are effects and descriptions of them.
int AudioBinding::addBusEffect(lua_State* L) {
    const haylen::audio::Mixer::BusId bus = lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1);
    haylen::audio::Mixer& mixer = getMixer(L);
    if (std::shared_ptr<haylen::audio::Effect> effect = EffectBinding::test(L, 2)) {
        mixer.addBusEffect(bus, std::move(effect));
        return 0;
    }

    for (std::shared_ptr<haylen::audio::Effect>& effect : EffectBinding::readChain(L, 2, "A bus takes an audio effect or a list of audio effects and descriptions of them.")) {
        mixer.addBusEffect(bus, std::move(effect));
    }

    return 0;
}

int AudioBinding::removeBusEffect(lua_State* L) {
    getMixer(L).removeBusEffect(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1), *EffectBinding::check(L, 2));
    return 0;
}

int AudioBinding::busEffects(lua_State* L) {
    pushEffects(L, getMixer(L).getBusEffects(lua::Stack::read<haylen::audio::Mixer::BusId>(L, 1)));
    return 1;
}

int AudioBinding::buses(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getBuses());
    return 1;
}

// Lists every bus in the order the mixer made them as `{name, voices, playing, paused, processing}`.
int AudioBinding::busStats(lua_State* L) {
    std::vector<haylen::audio::Mixer::BusStats> stats;
    getMixer(L).readBusStats(stats);
    lua_createtable(L, static_cast<int>(stats.size()), 0);
    lua_Integer position = 1;
    for (const haylen::audio::Mixer::BusStats& bus : stats) {
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, bus.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, bus.voices);
        lua_setfield(L, -2, "voices");
        lua::Stack::push(L, bus.playing);
        lua_setfield(L, -2, "playing");
        lua::Stack::push(L, bus.paused);
        lua_setfield(L, -2, "paused");
        lua::Stack::push(L, bus.processing);
        lua_setfield(L, -2, "processing");
        lua_rawseti(L, -2, position++);
    }

    return 1;
}

int AudioBinding::setListener(lua_State* L) {
    getMixer(L).setListener(lua::Stack::read<haylen::audio::Listener>(L, 1));
    return 0;
}

int AudioBinding::listener(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getListener());
    return 1;
}

// Changes the fields that `setSpatialization({space, model, minDistance, maxDistance, rolloff, panDistance, doppler, speedOfSound, airAbsorption})` names in the settings of the space, the plane by default, and keeps the others.
int AudioBinding::setSpatialization(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kSpatializationFields});
    haylen::audio::Emitter::Space space = haylen::audio::Emitter::Space::Plane;
    fields.read("space", space);
    haylen::audio::Mixer& mixer = getMixer(L);
    haylen::audio::Spatialization settings = mixer.getSpatialization(space);
    fields.read("model", settings.model);
    fields.read("minDistance", settings.minDistance);
    fields.read("maxDistance", settings.maxDistance);
    fields.read("rolloff", settings.rolloff);
    fields.read("panDistance", settings.panDistance);
    fields.read("doppler", settings.doppler);
    fields.read("speedOfSound", settings.speedOfSound);
    fields.read("airAbsorption", settings.airAbsorption);
    mixer.setSpatialization(space, settings);
    return 0;
}

int AudioBinding::spatialization(lua_State* L) {
    const haylen::audio::Emitter::Space space = readSpace(L, 1);
    const haylen::audio::Spatialization& settings = getMixer(L).getSpatialization(space);
    lua_createtable(L, 0, 9);
    lua::Stack::push(L, space);
    lua_setfield(L, -2, "space");
    lua::Stack::push(L, settings.model);
    lua_setfield(L, -2, "model");
    lua::Stack::push(L, settings.minDistance);
    lua_setfield(L, -2, "minDistance");
    lua::Stack::push(L, settings.maxDistance);
    lua_setfield(L, -2, "maxDistance");
    lua::Stack::push(L, settings.rolloff);
    lua_setfield(L, -2, "rolloff");
    lua::Stack::push(L, settings.panDistance);
    lua_setfield(L, -2, "panDistance");
    lua::Stack::push(L, settings.doppler);
    lua_setfield(L, -2, "doppler");
    lua::Stack::push(L, settings.speedOfSound);
    lua_setfield(L, -2, "speedOfSound");
    lua::Stack::push(L, settings.airAbsorption);
    lua_setfield(L, -2, "airAbsorption");
    return 1;
}

int AudioBinding::distanceGain(lua_State* L) {
    const auto distance = lua::Stack::read<float>(L, 1);
    lua::Stack::push(L, getMixer(L).getSpatialization(readSpace(L, 2)).getGain(distance));
    return 1;
}

int AudioBinding::sampleRate(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getSampleRate());
    return 1;
}

int AudioBinding::channels(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getChannels());
    return 1;
}

// Returns `{kind, speakers}`, the named layout of the mix, or nil for another layout that the output reports, and the names of its speakers in the order of its channels.
int AudioBinding::channelLayout(lua_State* L) {
    const haylen::audio::ChannelLayout& layout = getMixer(L).getLayout();
    const std::vector<haylen::audio::ChannelLayout::Speaker>& speakers = layout.getSpeakers();
    lua_createtable(L, 0, 2);
    if (const std::optional<haylen::audio::ChannelLayout::Kind> kind = layout.getKind()) {
        lua::Stack::push(L, *kind);
        lua_setfield(L, -2, "kind");
    }

    lua_createtable(L, static_cast<int>(speakers.size()), 0);
    for (std::size_t index = 0; index < speakers.size(); ++index) {
        lua::Stack::push(L, speakers[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "speakers");
    return 1;
}

int AudioBinding::hasDevice(lua_State* L) {
    lua::Stack::push(L, getMixer(L).hasDevice());
    return 1;
}

int AudioBinding::outputAvailable(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isOutputAvailable());
    return 1;
}

int AudioBinding::outputOpening(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isOutputOpening());
    return 1;
}

int AudioBinding::outputState(lua_State* L) {
    lua::Stack::push(L, haylen::audio::Mixer::outputStateName(getMixer(L).getOutputState()));
    return 1;
}

int AudioBinding::outputLatency(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getOutputLatency());
    return 1;
}

int AudioBinding::outputMuted(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isOutputMuted());
    return 1;
}

int AudioBinding::setBackground(lua_State* L) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    engine.getService<haylen::audio::Audio>().setBackground(engine, lua::Stack::read<bool>(L, 1));
    return 0;
}

int AudioBinding::background(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).isBackgroundAudio());
    return 1;
}

int AudioBinding::setHoldingPlays(lua_State* L) {
    getClient(L).setHoldingPlays(lua::Stack::read<bool>(L, 1));
    return 0;
}

int AudioBinding::holdingPlays(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isHoldingPlays());
    return 1;
}

int AudioBinding::restartOutput(lua_State* L) {
    getClient(L).restartOutput();
    return 0;
}

int AudioBinding::soundChannels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Sound>(L, 1).getChannels());
    return 1;
}

int AudioBinding::soundSampleRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Sound>(L, 1).getSampleRate());
    return 1;
}

int AudioBinding::soundFrameCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Sound>(L, 1).getFrameCount());
    return 1;
}

int AudioBinding::soundStreamed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Sound>(L, 1).isStreamed());
    return 1;
}

int AudioBinding::soundSeekable(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Sound>(L, 1).isSeekable());
    return 1;
}

int AudioBinding::soundDuration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::audio::Sound>(L, 1).getDuration());
    return 1;
}

// The waveform measures on the task pool, so a long streamed sound never holds a frame.
int AudioBinding::soundWaveformAsync(lua_State* L) {
    const haylen::audio::Sound& sound = lua::Userdata::check<haylen::audio::Sound>(L, 1);
    const lua_Integer columns = luaL_checkinteger(L, 2);
    if (columns < 1 || static_cast<std::uint64_t>(columns) > haylen::audio::Waveform::kMaxColumns) {
        return luaL_error(L, "A waveform takes from 1 to %d columns.", static_cast<int>(haylen::audio::Waveform::kMaxColumns));
    }

    static_cast<void>(lua::Options::find(L, 3, {lua::Promise::kTieOptions}));
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto count = static_cast<std::size_t>(columns);

    // clang-format off
    engine.getJobs().run([sound, count] { return haylen::audio::Waveform::measure(sound, count); }, [promise](haylen::core::JobSystem::Result<haylen::audio::Waveform> result) {
        promise.settle(std::move(result), &AudioBinding::pushWaveform);
    });
    // clang-format on
    promise.tie(L, 3, "sound:waveformAsync");
    promise.push(L);
    return 1;
}

void AudioBinding::pushWaveform(lua_State* L, const haylen::audio::Waveform& waveform) {
    const std::span<const haylen::audio::Waveform::Column> columns = waveform.getColumns();
    const auto count = static_cast<int>(columns.size());
    lua_createtable(L, 0, 2);
    lua_createtable(L, count, 0);
    lua_createtable(L, count, 0);
    for (int index = 0; index < count; ++index) {
        const haylen::audio::Waveform::Column& column = columns[static_cast<std::size_t>(index)];
        lua_pushnumber(L, column.low);
        lua_rawseti(L, -3, index + 1);
        lua_pushnumber(L, column.high);
        lua_rawseti(L, -2, index + 1);
    }

    lua_setfield(L, -3, "high");
    lua_setfield(L, -2, "low");
}

haylen::audio::Mixer::VoiceId AudioBinding::checkVoice(lua_State* L) {
    return lua::Userdata::check<Voice>(L, 1).id;
}

int AudioBinding::getVoiceId(lua_State* L) {
    lua::Stack::push(L, checkVoice(L));
    return 1;
}

int AudioBinding::getVoiceVolume(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getVolume(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoiceVolume(lua_State* L) {
    getClient(L).setVolume(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePitch(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getPitch(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoicePitch(lua_State* L) {
    getClient(L).setPitch(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePan(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getPan(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoicePan(lua_State* L) {
    getClient(L).setPan(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoiceLowFrequencySend(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getLowFrequencySend(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoiceLowFrequencySend(lua_State* L) {
    getClient(L).setLowFrequencySend(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePanningModel(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getPanningModel(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoicePanningModel(lua_State* L) {
    getClient(L).setPanningModel(checkVoice(L), lua::Stack::read<haylen::audio::Mixer::PanningModel>(L, 3));
    return 0;
}

// Returns the place of a positional voice, a `Vec2` on the plane of a 2D scene or a `Vec3` in the world of a 3D scene, or nil for a voice that is not positional.
int AudioBinding::getVoiceOcclusion(lua_State* L) {
    const haylen::audio::Mixer::Occlusion occlusion = getMixer(L).getOcclusion(checkVoice(L));
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, occlusion.direct);
    lua_setfield(L, -2, "direct");
    lua::Stack::push(L, occlusion.reverb);
    lua_setfield(L, -2, "reverb");
    return 1;
}

// The occlusion takes a table of the shares of the direct sound and of the sound sent to the reverb buses that obstacles block, where a key that the table leaves out blocks nothing.
int AudioBinding::setVoiceOcclusion(lua_State* L) {
    luaL_checktype(L, 3, LUA_TTABLE);
    haylen::audio::MixerClient::Occlusion occlusion;
    const lua::Options fields(L, 3, {kOcclusionFields});
    fields.read("direct", occlusion.direct);
    fields.read("reverb", occlusion.reverb);
    getClient(L).setOcclusion(checkVoice(L), occlusion);
    return 0;
}

int AudioBinding::getVoiceBus(lua_State* L) {
    const std::optional<haylen::audio::Mixer::BusId> bus = getMixer(L).getVoiceBus(checkVoice(L));
    if (!bus) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *bus);
    return 1;
}

int AudioBinding::setVoiceBus(lua_State* L) {
    const haylen::audio::Mixer::BusId bus = lua::Stack::read<haylen::audio::Mixer::BusId>(L, 3);
    getClient(L).setVoiceBus(checkVoice(L), getClient(L).findBus(getMixer(L).getBusName(bus)));
    return 0;
}

// Returns the level that `send(bus)` sends the voice to the bus at, besides its own bus.
int AudioBinding::getVoiceSend(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getSend(checkVoice(L), lua::Stack::read<haylen::audio::Mixer::BusId>(L, 2)));
    return 1;
}

// Sends the voice to another bus with `setSend(bus, level)`, such as a reverb bus, besides its own bus, where a level of 0 ends the send.
int AudioBinding::setVoiceSend(lua_State* L) {
    const haylen::audio::Mixer::BusId bus = lua::Stack::read<haylen::audio::Mixer::BusId>(L, 2);
    getClient(L).setSend(checkVoice(L), getClient(L).findBus(getMixer(L).getBusName(bus)), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePosition(lua_State* L) {
    const std::optional<haylen::audio::Emitter> found = getMixer(L).getEmitter(checkVoice(L));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    if (found->space == haylen::audio::Emitter::Space::Plane) {
        lua::Stack::push(L, haylen::math::Vec2{found->position.x, found->position.y});
        return 1;
    }

    lua::Stack::push(L, found->position);
    return 1;
}

// Moves a voice to a `Vec2` or a table with `x` and `y` on the plane of a 2D scene, or to a `Vec3` or a table with `z` too in the world of a 3D scene, which makes it positional.
int AudioBinding::setVoicePosition(lua_State* L) {
    const haylen::audio::Mixer::VoiceId voice = checkVoice(L);
    if (lua::Userdata::test<haylen::math::Vec3>(L, 3) != nullptr || hasDepth(L, 3)) {
        getMixer(L).setPosition(voice, lua::Stack::read<haylen::math::Vec3>(L, 3));
        return 0;
    }

    if (lua::Userdata::test<haylen::math::Vec2>(L, 3) == nullptr && !lua_istable(L, 3)) {
        throw std::invalid_argument("The position of a voice is a \"Vec2\" on the plane of a 2D scene or a \"Vec3\" in the world of a 3D scene.");
    }

    getMixer(L).setPosition(voice, lua::Stack::read<haylen::math::Vec2>(L, 3));
    return 0;
}

bool AudioBinding::hasDepth(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return false;
    }

    const bool named = lua_getfield(L, index, "z") != LUA_TNIL;
    const bool listed = lua_geti(L, index, 3) != LUA_TNIL;
    lua_pop(L, 2);
    return named || listed;
}

int AudioBinding::getVoiceEmitter(lua_State* L) {
    const std::optional<haylen::audio::Emitter> found = getMixer(L).getEmitter(checkVoice(L));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    pushEmitter(L, *found);
    return 1;
}

int AudioBinding::setVoiceEmitter(lua_State* L) {
    getMixer(L).setEmitter(checkVoice(L), readEmitter(L, 3));
    return 0;
}

int AudioBinding::getVoiceCursor(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getCursor(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoiceCursor(lua_State* L) {
    getClient(L).setCursor(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::isVoicePaused(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isPaused(checkVoice(L)));
    return 1;
}

int AudioBinding::isVoiceActive(lua_State* L) {
    lua::Stack::push(L, getMixer(L).isActive(checkVoice(L)));
    return 1;
}

int AudioBinding::getVoiceProcessMode(lua_State* L) {
    lua::Stack::push(L, getMixer(L).getProcessMode(checkVoice(L)));
    return 1;
}

// Returns `{gain, pan, pitch, highGain, azimuth, spread, elevation, distance, left, right}`, what the spatializer gave a positional voice with the gain that each ear hears, or nil for a voice that is not positional.
int AudioBinding::getVoiceSpatialMix(lua_State* L) {
    const std::optional<haylen::audio::Spatializer::Mix> mix = getMixer(L).getSpatialMix(checkVoice(L));
    if (!mix) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 10);
    lua::Stack::push(L, mix->gain);
    lua_setfield(L, -2, "gain");
    lua::Stack::push(L, mix->pan);
    lua_setfield(L, -2, "pan");
    lua::Stack::push(L, mix->pitch);
    lua_setfield(L, -2, "pitch");
    lua::Stack::push(L, mix->highGain);
    lua_setfield(L, -2, "highGain");
    lua::Stack::push(L, mix->azimuth);
    lua_setfield(L, -2, "azimuth");
    lua::Stack::push(L, mix->spread);
    lua_setfield(L, -2, "spread");
    lua::Stack::push(L, mix->elevation);
    lua_setfield(L, -2, "elevation");
    lua::Stack::push(L, mix->distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, mix->getLeftGain());
    lua_setfield(L, -2, "left");
    lua::Stack::push(L, mix->getRightGain());
    lua_setfield(L, -2, "right");
    return 1;
}

int AudioBinding::getVoiceEffects(lua_State* L) {
    pushEffects(L, getMixer(L).getEffects(checkVoice(L)));
    return 1;
}

// Stops a voice with `voice:stop({fadeOut})`, at once or over `fadeOut` seconds.
int AudioBinding::stopVoice(lua_State* L) {
    const haylen::audio::Mixer::VoiceId voice = checkVoice(L);
    float fadeOut = 0.0F;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kStopFields})) {
        fields->read("fadeOut", fadeOut);
    }

    getClient(L).stop(voice, fadeOut);
    return 0;
}

int AudioBinding::pauseVoice(lua_State* L) {
    getClient(L).pause(checkVoice(L));
    return 0;
}

int AudioBinding::resumeVoice(lua_State* L) {
    getClient(L).resume(checkVoice(L));
    return 0;
}

int AudioBinding::addVoiceEffect(lua_State* L) {
    getMixer(L).addEffect(checkVoice(L), EffectBinding::check(L, 2));
    return 0;
}

int AudioBinding::removeVoiceEffect(lua_State* L) {
    getMixer(L).removeEffect(checkVoice(L), *EffectBinding::check(L, 2));
    return 0;
}

int AudioBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"newSound", &lua::Binding::native<&newSound>}, {"openStreamAsync", &lua::Binding::native<&openStreamAsync>}, {"newStream", &lua::Binding::native<&AudioStreamBinding::newStream>}, {"play", &lua::Binding::native<&play>}, {"setLimit", &lua::Binding::native<&setLimit>}, {"limit", &lua::Binding::native<&limit>}, {"seedVariation", &lua::Binding::native<&seedVariation>}, {"stopAll", &lua::Binding::native<&stopAll>}, {"voiceCount", &voiceCount}, {"pauseAll", &pauseAll}, {"resumeAll", &resumeAll}, {"interrupted", &interrupted}, {"newEffect", &lua::Binding::native<&EffectBinding::newEffect>}, {"newEffects", &lua::Binding::native<&EffectBinding::newEffects>}, {"playMusic", &lua::Binding::native<&playMusic>}, {"stopMusic", &lua::Binding::native<&stopMusic>}, {"music", &music}, {"addBus", &lua::Binding::native<&addBus>}, {"setBusVolume", &lua::Binding::native<&setBusVolume>}, {"busVolume", &lua::Binding::native<&busVolume>}, {"setBusMuted", &lua::Binding::native<&setBusMuted>}, {"busMuted", &lua::Binding::native<&busMuted>}, {"setBusProcessMode", &lua::Binding::native<&setBusProcessMode>}, {"busProcessMode", &lua::Binding::native<&busProcessMode>}, {"setBusPanningModel", &lua::Binding::native<&setBusPanningModel>}, {"busPanningModel", &lua::Binding::native<&busPanningModel>}, {"headphones", &lua::Binding::native<&headphones>}, {"newHrtfSet", &lua::Binding::native<&HrtfSetBinding::newHrtfSet>}, {"setHrtfSet", &lua::Binding::native<&HrtfSetBinding::setHrtfSet>}, {"hrtfSet", &lua::Binding::native<&HrtfSetBinding::hrtfSet>}, {"addBusEffect", &lua::Binding::native<&addBusEffect>}, {"removeBusEffect", &lua::Binding::native<&removeBusEffect>}, {"busEffects", &lua::Binding::native<&busEffects>}, {"buses", &buses}, {"busStats", &lua::Binding::native<&busStats>}, {"setListener", &lua::Binding::native<&setListener>}, {"listener", &lua::Binding::native<&listener>}, {"setSpatialization", &lua::Binding::native<&setSpatialization>}, {"spatialization", &lua::Binding::native<&spatialization>}, {"distanceGain", &lua::Binding::native<&distanceGain>}, {"sampleRate", &sampleRate}, {"channels", &channels}, {"channelLayout", &lua::Binding::native<&channelLayout>}, {"hasDevice", &hasDevice}, {"outputAvailable", &outputAvailable}, {"outputOpening", &outputOpening}, {"outputState", &outputState}, {"outputLatency", &outputLatency}, {"outputMuted", &outputMuted}, {"restartOutput", &lua::Binding::native<&restartOutput>}, {"tapMaster", &lua::Binding::native<&TapBinding::tapMaster>}, {"openInput", &lua::Binding::native<&CaptureBinding::openInput>}, {"addZone", &lua::Binding::native<&ZoneBinding::addZone>}, {"addSessionRequest", &lua::Binding::native<&SessionBinding::addSessionRequest>}, {"session", &lua::Binding::native<&SessionBinding::session>}, {"setBusSession", &lua::Binding::native<&SessionBinding::setBusSession>}, {"busSession", &lua::Binding::native<&SessionBinding::busSession>}, {"setBackground", &lua::Binding::native<&setBackground>}, {"background", &background}, {"setHoldingPlays", &lua::Binding::native<&setHoldingPlays>}, {"holdingPlays", &holdingPlays}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void AudioBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::audio::Sound>(L).property("duration", &soundDuration).property("channels", &soundChannels).property("sampleRate", &soundSampleRate).property("frameCount", &soundFrameCount).property("streamed", &soundStreamed).property("seekable", &soundSeekable).function("waveformAsync", &soundWaveformAsync).meta("__eq", &lua::Userdata::equal<haylen::audio::Sound>).install();
    lua::ClassBuilder<Voice>(L).property("id", &lua::Binding::native<&getVoiceId>).property("volume", &lua::Binding::native<&getVoiceVolume>, &lua::Binding::native<&setVoiceVolume>).property("pitch", &lua::Binding::native<&getVoicePitch>, &lua::Binding::native<&setVoicePitch>).property("pan", &lua::Binding::native<&getVoicePan>, &lua::Binding::native<&setVoicePan>).property("lowFrequencySend", &lua::Binding::native<&getVoiceLowFrequencySend>, &lua::Binding::native<&setVoiceLowFrequencySend>).property("occlusion", &lua::Binding::native<&getVoiceOcclusion>, &lua::Binding::native<&setVoiceOcclusion>).property("bus", &lua::Binding::native<&getVoiceBus>, &lua::Binding::native<&setVoiceBus>).property("panningModel", &lua::Binding::native<&getVoicePanningModel>, &lua::Binding::native<&setVoicePanningModel>).property("position", &lua::Binding::native<&getVoicePosition>, &lua::Binding::native<&setVoicePosition>).property("emitter", &lua::Binding::native<&getVoiceEmitter>, &lua::Binding::native<&setVoiceEmitter>).property("cursor", &lua::Binding::native<&getVoiceCursor>, &lua::Binding::native<&setVoiceCursor>).property("paused", &lua::Binding::native<&isVoicePaused>).property("active", &lua::Binding::native<&isVoiceActive>).property("processMode", &lua::Binding::native<&getVoiceProcessMode>).property("spatialMix", &lua::Binding::native<&getVoiceSpatialMix>).property("effects", &lua::Binding::native<&getVoiceEffects>).function("stop", &lua::Binding::native<&stopVoice>).function("pause", &lua::Binding::native<&pauseVoice>).function("resume", &lua::Binding::native<&resumeVoice>).function("send", &lua::Binding::native<&getVoiceSend>).function("setSend", &lua::Binding::native<&setVoiceSend>).function("addEffect", &lua::Binding::native<&addVoiceEffect>).function("removeEffect", &lua::Binding::native<&removeVoiceEffect>).meta("__eq", &lua::Userdata::equal<Voice>).install();
    EffectBinding::install(L);
    HrtfSetBinding::install(L);
    TapBinding::install(L);
    CaptureBinding::install(L);
    ZoneBinding::install(L);
    AudioStreamBinding::install(L);
    lua::Binding::preload(L, "haylen.audio", &open);
}

} // namespace haylen::lua::audio
