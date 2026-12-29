#include "audio/AudioBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "audio/AudioBus.hpp"
#include "audio/AudioPlace.hpp"
#include "audio/AudioStreamBinding.hpp"
#include "audio/CaptureBinding.hpp"
#include "audio/EffectBinding.hpp"
#include "audio/HrtfSetBinding.hpp"
#include "audio/SessionBinding.hpp"
#include "audio/TapBinding.hpp"
#include "audio/ZoneBinding.hpp"
#include "core/EventsBinding.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/EffectObject.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/audio/Waveform.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/net/RemoteFiles.hpp"
#include "haylen/net/RemoteFilesPlugin.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::audio {

// Everything a script asks of the mixer goes through the service of the contract, so a plugin that provides the mixer of the app hears it and answers it.
haylen::audio::MixerClient AudioBinding::getClient(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::audio::MixerClient>();
}

// The options of a play are read in one pass over the keys the table holds, because sound effects play often, and a voice plays on the bus `sfx` unless they name another.
AudioBinding::PlayRequest AudioBinding::readPlayOptions(lua_State* L, int index, std::span<const std::string_view> fields) {
    PlayRequest request;
    request.options = haylen::audio::MixerValues::makePlayOptions(findBus(L, kEffectsBus));
    if (lua_isnoneornil(L, index)) {
        return request;
    }

    luaL_checktype(L, index, LUA_TTABLE);

    // A voice becomes positional when the options give it a place on the plane of a 2D scene or in the world of a 3D scene.
    haylen::audio::MixerClient::PlayOptions& options = request.options;
    std::optional<float> x;
    std::optional<float> y;
    std::optional<AudioPlace> position;
    std::optional<haylen::math::Vec3> velocity;
    std::optional<haylen::math::Vec3> direction;
    std::optional<haylen::audio::Emitter::Cone> cone;
    std::optional<FalloffFields> falloff;
    // clang-format off
    lua::Table::readFields(L, index, fields, {}, [L, &request, &options, &x, &y, &position, &velocity, &direction, &cone, &falloff](std::string_view key) {
        if (key == "bus") {
            AudioBus bus;
            lua::Table::readValue(L, key, bus);
            options.bus = bus.handle;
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
            for (std::shared_ptr<haylen::audio::Effect>& effect : EffectBinding::readChain(L, -1, "The option \"effects\" must be a list of audio effects and descriptions of them.")) {
                request.effects.emplace_back(std::move(effect));
            }
        } else if (key == "priority") {
            int priority = 0;
            lua::Table::readValue(L, key, priority);
            if (priority < 0 || priority > 255) {
                throw std::runtime_error("The priority of a voice runs from 0 to 255.");
            }

            options.priority = static_cast<std::uint32_t>(priority);
        } else if (key == "loopStart") {
            lua::Table::readValue(L, key, options.loopStart);
        } else if (key == "loopEnd") {
            lua::Table::readValue(L, key, options.loopEnd);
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
        } else if (key == "falloff") {
            falloff = readFalloff(L);
        }
    });
    // clang-format on
    const bool plane = x || y;
    if (plane && position) {
        throw std::runtime_error("A voice takes \"x\" and \"y\" on the plane of a 2D scene or \"position\", not both.");
    }

    if (!plane && !position) {
        if (velocity || direction || cone || falloff) {
            throw std::runtime_error("The options \"velocity\", \"direction\", \"cone\" and \"falloff\" need the place of the voice in \"x\" and \"y\" or in \"position\".");
        }

        return request;
    }

    haylen::audio::Emitter placed = plane ? haylen::audio::Emitter::onPlane({x.value_or(0.0F), y.value_or(0.0F)}) : haylen::audio::Emitter{.space = position->space, .position = position->value};
    placed.velocity = velocity;
    placed.direction = direction.value_or(placed.direction);
    placed.cone = cone.value_or(placed.cone);
    if (falloff) {
        placed.falloff = makeFalloff(L, *falloff, placed.space);
    }

    options.positional = true;
    options.emitter = haylen::audio::MixerValues::fromEmitter(placed);
    return request;
}

// The mixer owns the effects from the call on, also when the call fails, so the request lets go of none of them.
const haylen::audio::MixerClient::PlayOptions& AudioBinding::takeEffects(PlayRequest& request) {
    request.taken.clear();
    request.taken.reserve(request.effects.size());
    for (haylen::audio::EffectObject& effect : request.effects) {
        request.taken.push_back(effect.take().getObject());
    }

    request.options.effects = request.taken;
    return request.options;
}

HaylenHandle AudioBinding::findBus(lua_State* L, std::string_view name) {
    return getClient(L).findBus(name);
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

AudioBinding::FalloffFields AudioBinding::readFalloff(lua_State* L) {
    lua::Table::requireType(L, "falloff", LUA_TTABLE);
    const lua::Options fields(L, lua_gettop(L), {kFalloffFields});
    FalloffFields falloff;
    fields.read("model", falloff.model);
    fields.read("minDistance", falloff.minDistance);
    fields.read("maxDistance", falloff.maxDistance);
    fields.read("rolloff", falloff.rolloff);
    return falloff;
}

haylen::audio::Emitter::Falloff AudioBinding::makeFalloff(lua_State* L, const FalloffFields& fields, haylen::audio::Emitter::Space space) {
    const haylen::audio::SpatializerClient::Spatialization settings = getClient(L).getSpatialization(space);
    return {.model = fields.model.value_or(settings.model), .minDistance = fields.minDistance.value_or(settings.minDistance), .maxDistance = fields.maxDistance.value_or(settings.maxDistance), .rolloff = fields.rolloff.value_or(settings.rolloff)};
}

// Reads `{space, position, velocity, direction, cone, falloff}`. The position tells the space, which a table without one names, and the other keys that the table leaves out take the defaults of an emitter whose velocity the mixer measures.
haylen::audio::Emitter AudioBinding::readEmitter(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kEmitterFields});
    haylen::audio::Emitter value;
    std::optional<AudioPlace> position;
    fields.read("position", position);
    value.space = readSpace(fields, "The emitter of a voice", {{"position", position}});
    value.position = position ? position->value : value.position;
    fields.read("velocity", value.velocity);
    fields.read("direction", value.direction);

    lua_getfield(L, index, "cone");
    if (!lua_isnil(L, -1)) {
        value.cone = readCone(L);
    }

    lua_pop(L, 1);
    lua_getfield(L, index, "falloff");
    if (!lua_isnil(L, -1)) {
        value.falloff = makeFalloff(L, readFalloff(L), value.space);
    }

    lua_pop(L, 1);
    return value;
}

void AudioBinding::pushEmitter(lua_State* L, const haylen::audio::Emitter& value) {
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, value.space);
    lua_setfield(L, -2, "space");
    lua::Stack::push(L, AudioPlace{.value = value.position, .space = value.space});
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
    if (value.falloff) {
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, value.falloff->model);
        lua_setfield(L, -2, "model");
        lua::Stack::push(L, value.falloff->minDistance);
        lua_setfield(L, -2, "minDistance");
        lua::Stack::push(L, value.falloff->maxDistance);
        lua_setfield(L, -2, "maxDistance");
        lua::Stack::push(L, value.falloff->rolloff);
        lua_setfield(L, -2, "rolloff");
        lua_setfield(L, -2, "falloff");
    }
}

haylen::audio::Emitter::Space AudioBinding::readSpace(const lua::Options& fields, std::string_view subject, std::initializer_list<NamedPlace> places, std::optional<haylen::audio::Emitter::Space> before) {
    using Names = haylen::core::EnumNames<haylen::audio::Emitter::Space>;

    std::optional<haylen::audio::Emitter::Space> space = before;
    std::string_view teller = "space";
    fields.read("space", space);
    for (const auto& [key, place] : places) {
        if (!place) {
            continue;
        }

        if (space && *space != place->space) {
            throw std::invalid_argument(std::format("{} lies in two spaces: its \"{}\" tells \"{}\" and its \"{}\" tells \"{}\". A place of \"x\" and \"y\" lies on the \"plane\" of a 2D scene and one with \"z\" too in the \"world\" of a 3D scene.", subject, teller, Names::name(*space), key, Names::name(place->space)));
        }

        space = place->space;
        teller = key;
    }

    if (!space) {
        const std::string place = places.size() == 0 ? std::string() : std::format("a \"{}\", whose type tells its space, or ", places.begin()->key);
        throw std::invalid_argument(std::format("{} needs {}the option \"space\", \"plane\" for a 2D scene or \"world\" for a 3D scene.", subject, place));
    }

    return *space;
}

// The sink reaches each effect during its write alone, so it keeps the effect of the engine behind it, and an effect of a plugin has no Lua class to keep.
void AudioBinding::collectEffect(void* user, const void* item) noexcept {
    auto& list = *static_cast<EffectList*>(user);
    try {
        const haylen::audio::MixerClient::EffectEntry entry = haylen::core::ContractStruct::read<haylen::audio::MixerClient::EffectEntry>(item);
        std::shared_ptr<haylen::audio::Effect> effect = haylen::audio::EffectObject::find(entry.effect);
        if (effect == nullptr) {
            list.foreign = true;
            return;
        }

        list.effects.push_back(std::move(effect));
    } catch (...) {
        list.failure = std::current_exception();
    }
}

void AudioBinding::pushEffects(lua_State* L, EffectList& list) {
    if (list.failure) {
        std::rethrow_exception(list.failure);
    }

    if (list.foreign) {
        throw std::invalid_argument("The chain holds an audio effect of a plugin, which has no Lua class.");
    }

    lua_createtable(L, static_cast<int>(list.effects.size()), 0);
    lua_Integer position = 1;
    for (const std::shared_ptr<haylen::audio::Effect>& effect : list.effects) {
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

// Makes a sound from bytes with `newSound(bytes, options)`, a string or a data view: a WAV, Ogg Vorbis, Ogg Opus, MP3 or FLAC file, decoded unless `{stream = true}`, or raw samples with `{format = 'float32' or 'int16', sampleRate, channels}`.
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
        refused.reject(haylen::core::Failure{.code = "unsupported", .message = refusal, .data = nullptr});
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
    haylen::net::RemoteFile::run<haylen::audio::Sound>(file, [files, file, &decoders, options, readAhead] { return openRemote(files, file, decoders, options, readAhead); }, [promise](haylen::core::Result<haylen::audio::Sound> result) {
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
        return haylen::audio::Sound::live(decoders, file, [files, address, options] { return files->start(address, options); }, address);
    }

    const std::uint64_t size = file->getSize();
    const haylen::net::RemoteFile::Kind kind = file->getKind();
    haylen::audio::Sound sound = haylen::audio::Sound::stream(decoders, file, address);
    const float duration = sound.getDuration();
    if (kind != haylen::net::RemoteFile::Kind::Ranges || duration <= 0.0F) {
        return sound;
    }

    const double bytes = std::ceil(readAhead * static_cast<double>(size) / static_cast<double>(duration));
    const std::uint64_t most = options.cacheBytes / 2 - haylen::net::RemoteFile::kBlockBytes;
    if (bytes > static_cast<double>(most)) {
        throw std::invalid_argument(std::format("The read-ahead of {} seconds of \"{}\" takes {:.0f} bytes, more than half of its cache of {} bytes. Raise \"cacheSize\" or lower \"readAhead\".", readAhead, address, bytes, options.cacheBytes));
    }

    file->setReadAhead(std::max(static_cast<std::uint64_t>(bytes), haylen::net::RemoteFile::kReadyBytes));
    return sound;
}

int AudioBinding::play(lua_State* L) {
    const haylen::audio::SoundObject sound(lua::Stack::read<haylen::audio::Sound>(L, 1));
    PlayRequest request = readPlayOptions(L, 2, kPlayFields);
    lua::Stack::push(L, Voice{getClient(L).play(sound.getClient(), takeEffects(request))});
    return 1;
}

// Limits a sound with `setLimit(sound, {voices = 4, cooldown = 0.03, steal = 'oldest'})`, where no voices and no cooldown remove the limit.
int AudioBinding::setLimit(lua_State* L) {
    const haylen::audio::Sound sound = lua::Stack::read<haylen::audio::Sound>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kLimitFields});
    haylen::audio::MixerClient::Limit limit{.steal = haylen::audio::MixerClient::Steal::Oldest};
    fields.read("voices", limit.voices);
    fields.read("cooldown", limit.cooldown);
    std::string steal;
    fields.read("steal", steal);
    if (!steal.empty()) {
        const std::optional<haylen::audio::MixerClient::Steal> found = haylen::core::EnumNames<haylen::audio::MixerClient::Steal>::fromName(steal);
        if (!found) {
            throw std::runtime_error("The \"steal\" of a sound limit must be \"oldest\", \"quietest\" or \"none\".");
        }

        limit.steal = *found;
    }

    getClient(L).setLimit(haylen::audio::SoundObject(sound).getClient(), limit);
    return 0;
}

// A sound without a limit answers nil, which the mixer tells with `notFound`.
int AudioBinding::limit(lua_State* L) {
    const haylen::audio::SoundObject sound(lua::Stack::read<haylen::audio::Sound>(L, 1));
    haylen::audio::MixerClient::Limit found{};
    try {
        found = getClient(L).getLimit(sound.getClient());
    } catch (const haylen::core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }

        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 3);
    lua_pushinteger(L, static_cast<lua_Integer>(found.voices));
    lua_setfield(L, -2, "voices");
    lua::Stack::push(L, found.cooldown);
    lua_setfield(L, -2, "cooldown");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::audio::MixerClient::Steal>::name(found.steal));
    lua_setfield(L, -2, "steal");
    return 1;
}

int AudioBinding::seedVariation(lua_State* L) {
    getClient(L).seedVariation(lua::Stack::read<std::uint64_t>(L, 1));
    return 0;
}

float AudioBinding::readFade(lua_State* L, int index, std::span<const std::string_view, 1> field, float fallback) {
    float seconds = fallback;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {lua::Table::FieldNames(field)})) {
        fields->read(field.front().data(), seconds);
    }

    return seconds;
}

int AudioBinding::stopAll(lua_State* L) {
    getClient(L).stopAll(readFade(L, 1, kStopFields, 0.0F));
    return 0;
}

int AudioBinding::voiceCount(lua_State* L) {
    lua::Stack::push(L, getClient(L).getVoiceCount());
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
    lua::Stack::push(L, getClient(L).isInterrupted());
    return 1;
}

// Plays a track with the defaults of the music of the mixer, on the bus `music`, unless the options name others.
int AudioBinding::playMusic(lua_State* L) {
    const haylen::audio::SoundObject sound(lua::Stack::read<haylen::audio::Sound>(L, 1));
    haylen::audio::MixerClient::MusicOptions options = haylen::audio::MixerValues::makeMusicOptions(findBus(L, kMusicBus));
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kMusicFields});
        AudioBus bus{.handle = options.bus};
        fields.read("bus", bus);
        options.bus = bus.handle;
        fields.read("volume", options.volume);
        fields.read("fade", options.fade);
        fields.read("loop", options.loop);
        fields.read("startAt", options.startAt);
        fields.read("loopStart", options.loopStart);
        fields.read("loopEnd", options.loopEnd);
    }

    lua::Stack::push(L, Voice{getClient(L).playMusic(sound.getClient(), options)});
    return 1;
}

int AudioBinding::stopMusic(lua_State* L) {
    getClient(L).stopMusic(readFade(L, 1, kStopFields, 1.0F));
    return 0;
}

// Answers nil while no track plays, which the mixer tells with `notFound`.
int AudioBinding::music(lua_State* L) {
    haylen::audio::SoundClient track;
    try {
        track = getClient(L).getMusic();
    } catch (const haylen::core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }

        lua_pushnil(L);
        return 1;
    }

    const haylen::audio::Sound current = haylen::audio::SoundObject::find(track);
    track.release();
    if (!current.isValid()) {
        throw std::invalid_argument("The music track that plays is a sound of a plugin, which has no Lua class.");
    }

    lua::Stack::push(L, current);
    return 1;
}

int AudioBinding::addBus(lua_State* L) {
    const std::string name = lua::Stack::read<std::string>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kBusFields});
    AudioBus parent{.handle = findBus(L, kMasterBus)};
    if (fields) {
        fields->read("parent", parent);
    }

    HaylenOwner owner = 0;
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, lua::Owners::pushOwner(L, fields), owner);
    try {
        getClient(L).addBus({.name = name, .parent = parent.handle}, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    return 0;
}

int AudioBinding::removeBus(lua_State* L) {
    getClient(L).removeBus(lua::Stack::read<AudioBus>(L, 1).handle);
    return 0;
}

int AudioBinding::setBusVolume(lua_State* L) {
    getClient(L).setBusVolume(lua::Stack::read<AudioBus>(L, 1).handle, lua::Stack::read<float>(L, 2), readFade(L, 3, kBusVolumeFields, 0.0F));
    return 0;
}

int AudioBinding::busVolume(lua_State* L) {
    lua::Stack::push(L, getClient(L).getBusVolume(lua::Stack::read<AudioBus>(L, 1).handle));
    return 1;
}

int AudioBinding::setBusMuted(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 1).handle;
    if (lua::Stack::read<bool>(L, 2)) {
        getClient(L).muteBus(bus);
        return 0;
    }

    getClient(L).unmuteBus(bus);
    return 0;
}

int AudioBinding::busMuted(lua_State* L) {
    lua::Stack::push(L, getClient(L).isBusMuted(lua::Stack::read<AudioBus>(L, 1).handle));
    return 1;
}

int AudioBinding::setBusProcessMode(lua_State* L) {
    getClient(L).setBusProcessMode(lua::Stack::read<AudioBus>(L, 1).handle, lua::Stack::read<haylen::core::ProcessMode>(L, 2));
    return 0;
}

int AudioBinding::busProcessMode(lua_State* L) {
    lua::Stack::push(L, getClient(L).getBusProcessMode(lua::Stack::read<AudioBus>(L, 1).handle));
    return 1;
}

int AudioBinding::setBusPanningModel(lua_State* L) {
    getClient(L).setBusPanningModel(lua::Stack::read<AudioBus>(L, 1).handle, lua::Stack::read<haylen::audio::MixerClient::PanningModel>(L, 2));
    return 0;
}

int AudioBinding::busPanningModel(lua_State* L) {
    lua::Stack::push(L, getClient(L).getBusPanningModel(lua::Stack::read<AudioBus>(L, 1).handle));
    return 1;
}

int AudioBinding::headphones(lua_State* L) {
    lua::Stack::push(L, getClient(L).getHeadphones());
    return 1;
}

// Adds an effect with `addBusEffect(bus, effect)`, or every effect of a chain in order with `addBusEffect(bus, list)`, whose entries are effects and descriptions of them.
int AudioBinding::addBusEffect(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 1).handle;
    const haylen::audio::MixerClient mixer = getClient(L);
    if (std::shared_ptr<haylen::audio::Effect> effect = EffectBinding::test(L, 2)) {
        haylen::audio::EffectObject lent(std::move(effect));
        mixer.addBusEffect(bus, lent.take());
        return 0;
    }

    // A chain joins the bus whole or not at all, so an effect that the bus refuses takes back the ones before it.
    const std::vector<std::shared_ptr<haylen::audio::Effect>> chain = EffectBinding::readChain(L, 2, "A bus takes an audio effect or a list of audio effects and descriptions of them.");
    std::size_t joined = 0;
    try {
        for (; joined < chain.size(); ++joined) {
            haylen::audio::EffectObject lent(chain[joined]);
            mixer.addBusEffect(bus, lent.take());
        }
    } catch (...) {
        for (std::size_t index = joined; index > 0; --index) {
            const haylen::audio::EffectObject lent(chain[index - 1]);
            mixer.removeBusEffect(bus, lent.getClient());
        }

        throw;
    }

    return 0;
}

int AudioBinding::removeBusEffect(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 1).handle;
    const haylen::audio::EffectObject lent(EffectBinding::check(L, 2));
    getClient(L).removeBusEffect(bus, lent.getClient());
    return 0;
}

int AudioBinding::busEffects(lua_State* L) {
    EffectList list;
    getClient(L).listBusEffects(lua::Stack::read<AudioBus>(L, 1).handle, HaylenSink{.write = &AudioBinding::collectEffect, .user = &list});
    pushEffects(L, list);
    return 1;
}

int AudioBinding::buses(lua_State* L) {
    BusList list;
    getClient(L).readBuses(HaylenSink{.write = &AudioBinding::collectBus, .user = &list});
    if (list.failure) {
        std::rethrow_exception(list.failure);
    }

    lua_createtable(L, static_cast<int>(list.buses.size()), 0);
    lua_Integer position = 1;
    for (const BusEntry& bus : list.buses) {
        lua::Stack::push(L, bus.name);
        lua_rawseti(L, -2, position++);
    }

    return 1;
}

// Lists every bus in the order the mixer made them as `{name, voices, playing, paused, processing}`.
int AudioBinding::busStats(lua_State* L) {
    BusList list;
    getClient(L).readBuses(HaylenSink{.write = &AudioBinding::collectBus, .user = &list});
    if (list.failure) {
        std::rethrow_exception(list.failure);
    }

    lua_createtable(L, static_cast<int>(list.buses.size()), 0);
    lua_Integer position = 1;
    for (const BusEntry& bus : list.buses) {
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

// The sink reaches the name of each bus during its write alone, so the list keeps a copy of it.
void AudioBinding::collectBus(void* user, const void* item) noexcept {
    auto& list = *static_cast<BusList*>(user);
    try {
        const haylen::audio::MixerClient::BusStats stats = haylen::core::ContractStruct::read<haylen::audio::MixerClient::BusStats>(item);
        list.buses.push_back({.name = std::string(stats.name), .voices = stats.voices, .playing = stats.playing, .paused = stats.paused, .processing = stats.processing});
    } catch (...) {
        list.failure = std::current_exception();
    }
}

// Lists the emitter of every positional voice as the tables that the property `emitter` of a voice returns.
int AudioBinding::emitters(lua_State* L) {
    EmitterList list;
    getClient(L).readEmitters(HaylenSink{.write = &AudioBinding::collectEmitter, .user = &list});
    if (list.failure) {
        std::rethrow_exception(list.failure);
    }

    lua_createtable(L, static_cast<int>(list.emitters.size()), 0);
    lua_Integer position = 1;
    for (const haylen::audio::Emitter& emitter : list.emitters) {
        pushEmitter(L, emitter);
        lua_rawseti(L, -2, position++);
    }

    return 1;
}

void AudioBinding::collectEmitter(void* user, const void* item) noexcept {
    auto& list = *static_cast<EmitterList*>(user);
    try {
        const haylen::audio::SpatializerClient::Emitter emitter = haylen::core::ContractStruct::read<haylen::audio::SpatializerClient::Emitter>(item);
        list.emitters.push_back(haylen::audio::MixerValues::toEmitter(emitter));
    } catch (...) {
        list.failure = std::current_exception();
    }
}

void AudioBinding::pushBuffering(lua_State* L, const haylen::audio::Mixer::AudioBuffering& event) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, Voice{.id = event.voice});
    lua_setfield(L, -2, "voice");
    lua::Stack::push(L, event.buffering);
    lua_setfield(L, -2, "buffering");
}

void AudioBinding::pushPlaybackFailed(lua_State* L, const haylen::audio::Mixer::AudioPlaybackFailed& event) {
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, Voice{.id = event.voice});
    lua_setfield(L, -2, "voice");
    lua::Stack::push(L, event.message);
    lua_setfield(L, -2, "message");
}

int AudioBinding::setListener(lua_State* L) {
    getClient(L).setListener(haylen::audio::MixerValues::fromListener(lua::Stack::read<haylen::audio::Listener>(L, 1)));
    return 0;
}

int AudioBinding::shiftOrigin(lua_State* L) {
    getClient(L).shiftOrigin(lua::Stack::read<haylen::math::DVec3>(L, 1));
    return 0;
}

int AudioBinding::listener(lua_State* L) {
    lua::Stack::push(L, haylen::audio::MixerValues::toListener(getClient(L).getListener()));
    return 1;
}

// Changes the fields that `setSpatialization({space, model, minDistance, maxDistance, rolloff, panDistance, doppler, speedOfSound, airAbsorption})` names in the settings of the space and keeps the others.
int AudioBinding::setSpatialization(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kSpatializationFields});
    const haylen::audio::Emitter::Space space = readSpace(fields, "The function \"audio.setSpatialization\"", {});
    const haylen::audio::MixerClient mixer = getClient(L);
    haylen::audio::Spatialization settings = haylen::audio::MixerValues::toSpatialization(mixer.getSpatialization(space));
    fields.read("model", settings.model);
    fields.read("minDistance", settings.minDistance);
    fields.read("maxDistance", settings.maxDistance);
    fields.read("rolloff", settings.rolloff);
    fields.read("panDistance", settings.panDistance);
    fields.read("doppler", settings.doppler);
    fields.read("speedOfSound", settings.speedOfSound);
    fields.read("airAbsorption", settings.airAbsorption);
    mixer.setSpatialization(space, haylen::audio::MixerValues::fromSpatialization(settings));
    return 0;
}

int AudioBinding::spatialization(lua_State* L) {
    const auto space = lua::Stack::read<haylen::audio::Emitter::Space>(L, 1);
    const haylen::audio::Spatialization settings = haylen::audio::MixerValues::toSpatialization(getClient(L).getSpatialization(space));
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
    const auto space = lua::Stack::read<haylen::audio::Emitter::Space>(L, 2);
    const haylen::audio::Spatialization settings = haylen::audio::MixerValues::toSpatialization(getClient(L).getSpatialization(space));
    lua::Stack::push(L, settings.getGain(distance));
    return 1;
}

int AudioBinding::sampleRate(lua_State* L) {
    lua::Stack::push(L, getClient(L).getFormat().sampleRate);
    return 1;
}

int AudioBinding::channels(lua_State* L) {
    lua::Stack::push(L, getClient(L).getFormat().channels);
    return 1;
}

// Returns `{kind, speakers}`, the named layout of the mix, or nil for another layout that the output reports, and the names of its speakers in the order of its channels.
int AudioBinding::channelLayout(lua_State* L) {
    const haylen::audio::MixerClient mixer = getClient(L);
    const std::uint32_t count = mixer.getFormat().channels;
    std::vector<haylen::audio::ChannelLayout::Speaker> speakers;
    speakers.reserve(count);
    for (std::uint32_t channel = 0; channel < count; ++channel) {
        speakers.push_back(mixer.getSpeaker(channel));
    }

    const haylen::audio::ChannelLayout layout(std::move(speakers));
    lua_createtable(L, 0, 2);
    if (const std::optional<haylen::audio::ChannelLayout::Kind> kind = layout.getKind()) {
        lua::Stack::push(L, *kind);
        lua_setfield(L, -2, "kind");
    }

    const std::vector<haylen::audio::ChannelLayout::Speaker>& listed = layout.getSpeakers();
    lua_createtable(L, static_cast<int>(listed.size()), 0);
    for (std::size_t index = 0; index < listed.size(); ++index) {
        lua::Stack::push(L, listed[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "speakers");
    return 1;
}

int AudioBinding::hasDevice(lua_State* L) {
    lua::Stack::push(L, getClient(L).hasDevice());
    return 1;
}

int AudioBinding::outputAvailable(lua_State* L) {
    lua::Stack::push(L, getClient(L).isOutputAvailable());
    return 1;
}

int AudioBinding::outputOpening(lua_State* L) {
    lua::Stack::push(L, getClient(L).isOutputOpening());
    return 1;
}

int AudioBinding::outputState(lua_State* L) {
    lua::Stack::push(L, getClient(L).getOutputState());
    return 1;
}

int AudioBinding::outputLatency(lua_State* L) {
    lua::Stack::push(L, getClient(L).getOutputLatency());
    return 1;
}

int AudioBinding::outputMuted(lua_State* L) {
    lua::Stack::push(L, getClient(L).isOutputMuted());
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
    lua::Stack::push(L, getClient(L).isHoldingPlays());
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
        throw std::runtime_error(std::format("A waveform takes from 1 to {} columns.", haylen::audio::Waveform::kMaxColumns));
    }

    static_cast<void>(lua::Options::find(L, 3, {lua::Promise::kTieOptions}));
    lua::Cancellation::check(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto count = static_cast<std::size_t>(columns);

    // clang-format off
    engine.getJobs().run([sound, count] { return haylen::audio::Waveform::measure(sound, count); }, [promise](haylen::core::Result<haylen::audio::Waveform> result) {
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

HaylenHandle AudioBinding::checkVoice(lua_State* L) {
    return lua::Userdata::check<Voice>(L, 1).id;
}

int AudioBinding::getVoiceId(lua_State* L) {
    lua::Stack::push(L, checkVoice(L));
    return 1;
}

int AudioBinding::getVoiceVolume(lua_State* L) {
    lua::Stack::push(L, getClient(L).getVolume(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoiceVolume(lua_State* L) {
    getClient(L).setVolume(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePitch(lua_State* L) {
    lua::Stack::push(L, getClient(L).getPitch(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoicePitch(lua_State* L) {
    getClient(L).setPitch(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePan(lua_State* L) {
    lua::Stack::push(L, getClient(L).getPan(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoicePan(lua_State* L) {
    getClient(L).setPan(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoiceLowFrequencySend(lua_State* L) {
    lua::Stack::push(L, getClient(L).getLowFrequencySend(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoiceLowFrequencySend(lua_State* L) {
    getClient(L).setLowFrequencySend(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::getVoicePanningModel(lua_State* L) {
    lua::Stack::push(L, getClient(L).getPanningModel(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoicePanningModel(lua_State* L) {
    getClient(L).setPanningModel(checkVoice(L), lua::Stack::read<haylen::audio::MixerClient::PanningModel>(L, 3));
    return 0;
}

int AudioBinding::getVoiceOcclusion(lua_State* L) {
    const haylen::audio::MixerClient::Occlusion occlusion = getClient(L).getOcclusion(checkVoice(L));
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

// Answers nil for a voice that ended, which the mixer tells with the handle 0.
int AudioBinding::getVoiceBus(lua_State* L) {
    const HaylenHandle bus = getClient(L).getVoiceBus(checkVoice(L));
    if (bus == 0) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, AudioBus{.handle = bus});
    return 1;
}

int AudioBinding::setVoiceBus(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 3).handle;
    getClient(L).setVoiceBus(checkVoice(L), bus);
    return 0;
}

// Returns the level that `send(bus)` sends the voice to the bus at, besides its own bus.
int AudioBinding::getVoiceSend(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 2).handle;
    lua::Stack::push(L, getClient(L).getSend(checkVoice(L), bus));
    return 1;
}

// Sends the voice to another bus with `setSend(bus, level)`, such as a reverb bus, besides its own bus, where a level of 0 ends the send.
int AudioBinding::setVoiceSend(lua_State* L) {
    const HaylenHandle bus = lua::Stack::read<AudioBus>(L, 2).handle;
    getClient(L).setSend(checkVoice(L), bus, lua::Stack::read<float>(L, 3));
    return 0;
}

// A voice that is not positional answers nil, which the mixer tells with `notFound`.
std::optional<haylen::audio::Emitter> AudioBinding::findEmitter(lua_State* L, HaylenHandle voice) {
    try {
        return haylen::audio::MixerValues::toEmitter(getClient(L).getEmitter(voice));
    } catch (const haylen::core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }

        return std::nullopt;
    }
}

// Returns the place of a positional voice, a `Vec2` on the plane of a 2D scene or a `Vec3` in the world of a 3D scene, or nil for a voice that is not positional.
int AudioBinding::getVoicePosition(lua_State* L) {
    const std::optional<haylen::audio::Emitter> found = findEmitter(L, checkVoice(L));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, AudioPlace{.value = found->position, .space = found->space});
    return 1;
}

// Moves a voice to a `Vec2` or a table with `x` and `y` on the plane of a 2D scene, or to a `Vec3` or a table with `z` too in the world of a 3D scene, which makes it positional, and keeps the rest of the emitter of a positional voice.
int AudioBinding::setVoicePosition(lua_State* L) {
    const HaylenHandle voice = checkVoice(L);
    haylen::audio::Emitter emitter = findEmitter(L, voice).value_or(haylen::audio::Emitter{});
    if (!lua::Stack::is<AudioPlace>(L, 3)) {
        throw std::invalid_argument("The position of a voice is a \"Vec2\" on the plane of a 2D scene or a \"Vec3\" in the world of a 3D scene.");
    }

    const auto place = lua::Stack::read<AudioPlace>(L, 3);
    emitter.space = place.space;
    emitter.position = place.value;
    getClient(L).setEmitter(voice, haylen::audio::MixerValues::fromEmitter(emitter));
    return 0;
}

int AudioBinding::getVoiceEmitter(lua_State* L) {
    const std::optional<haylen::audio::Emitter> found = findEmitter(L, checkVoice(L));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    pushEmitter(L, *found);
    return 1;
}

int AudioBinding::setVoiceEmitter(lua_State* L) {
    getClient(L).setEmitter(checkVoice(L), haylen::audio::MixerValues::fromEmitter(readEmitter(L, 3)));
    return 0;
}

int AudioBinding::getVoiceCursor(lua_State* L) {
    lua::Stack::push(L, getClient(L).getCursor(checkVoice(L)));
    return 1;
}

int AudioBinding::setVoiceCursor(lua_State* L) {
    getClient(L).setCursor(checkVoice(L), lua::Stack::read<float>(L, 3));
    return 0;
}

int AudioBinding::isVoicePaused(lua_State* L) {
    lua::Stack::push(L, getClient(L).isPaused(checkVoice(L)));
    return 1;
}

int AudioBinding::isVoiceActive(lua_State* L) {
    lua::Stack::push(L, getClient(L).isActive(checkVoice(L)));
    return 1;
}

int AudioBinding::getVoiceProcessMode(lua_State* L) {
    lua::Stack::push(L, getClient(L).getProcessMode(checkVoice(L)));
    return 1;
}

// Returns `{gain, pan, pitch, highGain, azimuth, spread, elevation, distance, left, right}`, what the spatializer gave a positional voice with the gain that each ear hears, or nil for a voice that is not positional.
int AudioBinding::getVoiceSpatialMix(lua_State* L) {
    std::optional<haylen::audio::Spatializer::Mix> mix;
    try {
        mix = haylen::audio::MixerValues::toMix(getClient(L).getSpatialMix(checkVoice(L)));
    } catch (const haylen::core::ContractError& error) {
        if (error.getResult() != HAYLEN_RESULT_NOT_FOUND) {
            throw;
        }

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
    EffectList list;
    getClient(L).listEffects(checkVoice(L), HaylenSink{.write = &AudioBinding::collectEffect, .user = &list});
    pushEffects(L, list);
    return 1;
}

// Stops a voice with `voice:stop({fadeOut})`, at once or over `fadeOut` seconds.
int AudioBinding::stopVoice(lua_State* L) {
    const HaylenHandle voice = checkVoice(L);
    getClient(L).stop(voice, readFade(L, 2, kStopFields, 0.0F));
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
    haylen::audio::EffectObject lent(EffectBinding::check(L, 2));
    getClient(L).addEffect(checkVoice(L), lent.take());
    return 0;
}

int AudioBinding::removeVoiceEffect(lua_State* L) {
    const haylen::audio::EffectObject lent(EffectBinding::check(L, 2));
    getClient(L).removeEffect(checkVoice(L), lent.getClient());
    return 0;
}

int AudioBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSound", &lua::Binding::native<&newSound>}, {"openStreamAsync", &lua::Binding::native<&openStreamAsync>}, {"newStream", &lua::Binding::native<&AudioStreamBinding::newStream>}, {"play", &lua::Binding::native<&play>}, {"setLimit", &lua::Binding::native<&setLimit>}, {"limit", &lua::Binding::native<&limit>}, {"seedVariation", &lua::Binding::native<&seedVariation>}, {"stopAll", &lua::Binding::native<&stopAll>}, {"voiceCount", &lua::Binding::native<&voiceCount>}, {"pauseAll", &lua::Binding::native<&pauseAll>}, {"resumeAll", &lua::Binding::native<&resumeAll>}, {"interrupted", &lua::Binding::native<&interrupted>}, {"newEffect", &lua::Binding::native<&EffectBinding::newEffect>}, {"newEffects", &lua::Binding::native<&EffectBinding::newEffects>}, {"playMusic", &lua::Binding::native<&playMusic>}, {"stopMusic", &lua::Binding::native<&stopMusic>}, {"music", &lua::Binding::native<&music>}, {"addBus", &lua::Binding::native<&addBus>}, {"removeBus", &lua::Binding::native<&removeBus>}, {"setBusVolume", &lua::Binding::native<&setBusVolume>}, {"busVolume", &lua::Binding::native<&busVolume>}, {"setBusMuted", &lua::Binding::native<&setBusMuted>}, {"busMuted", &lua::Binding::native<&busMuted>}, {"setBusProcessMode", &lua::Binding::native<&setBusProcessMode>}, {"busProcessMode", &lua::Binding::native<&busProcessMode>}, {"setBusPanningModel", &lua::Binding::native<&setBusPanningModel>}, {"busPanningModel", &lua::Binding::native<&busPanningModel>}, {"headphones", &lua::Binding::native<&headphones>}, {"newHrtfSet", &lua::Binding::native<&HrtfSetBinding::newHrtfSet>}, {"setHrtfSet", &lua::Binding::native<&HrtfSetBinding::setHrtfSet>}, {"hrtfSet", &lua::Binding::native<&HrtfSetBinding::hrtfSet>}, {"addBusEffect", &lua::Binding::native<&addBusEffect>}, {"removeBusEffect", &lua::Binding::native<&removeBusEffect>}, {"busEffects", &lua::Binding::native<&busEffects>}, {"buses", &lua::Binding::native<&buses>}, {"busStats", &lua::Binding::native<&busStats>}, {"emitters", &lua::Binding::native<&emitters>}, {"setListener", &lua::Binding::native<&setListener>}, {"shiftOrigin", &lua::Binding::native<&shiftOrigin>}, {"listener", &lua::Binding::native<&listener>}, {"setSpatialization", &lua::Binding::native<&setSpatialization>}, {"spatialization", &lua::Binding::native<&spatialization>}, {"distanceGain", &lua::Binding::native<&distanceGain>}, {"sampleRate", &lua::Binding::native<&sampleRate>}, {"channels", &lua::Binding::native<&channels>}, {"channelLayout", &lua::Binding::native<&channelLayout>}, {"hasDevice", &lua::Binding::native<&hasDevice>}, {"outputAvailable", &lua::Binding::native<&outputAvailable>}, {"outputOpening", &lua::Binding::native<&outputOpening>}, {"outputState", &lua::Binding::native<&outputState>}, {"outputLatency", &lua::Binding::native<&outputLatency>}, {"outputMuted", &lua::Binding::native<&outputMuted>}, {"restartOutput", &lua::Binding::native<&restartOutput>}, {"tapMaster", &lua::Binding::native<&TapBinding::tapMaster>}, {"openInput", &lua::Binding::native<&CaptureBinding::openInput>}, {"addZone", &lua::Binding::native<&ZoneBinding::addZone>}, {"addSessionRequest", &lua::Binding::native<&SessionBinding::addSessionRequest>}, {"endInterruptionAsync", &lua::Binding::native<&SessionBinding::endInterruptionAsync>}, {"session", &lua::Binding::native<&SessionBinding::session>}, {"setBusSession", &lua::Binding::native<&SessionBinding::setBusSession>}, {"busSession", &lua::Binding::native<&SessionBinding::busSession>}, {"setBackground", &lua::Binding::native<&setBackground>}, {"background", &lua::Binding::native<&background>}, {"setHoldingPlays", &lua::Binding::native<&setHoldingPlays>}, {"holdingPlays", &lua::Binding::native<&holdingPlays>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void AudioBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::audio::Sound>(L).property("duration", &lua::Binding::native<&soundDuration>).property("channels", &lua::Binding::native<&soundChannels>).property("sampleRate", &lua::Binding::native<&soundSampleRate>).property("frameCount", &lua::Binding::native<&soundFrameCount>).property("streamed", &lua::Binding::native<&soundStreamed>).property("seekable", &lua::Binding::native<&soundSeekable>).function("waveformAsync", &lua::Binding::native<&soundWaveformAsync>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::audio::Sound>>).install();
    lua::core::EventsBinding::addPayload<haylen::audio::Mixer::AudioBuffering>(&pushBuffering);
    lua::core::EventsBinding::addPayload<haylen::audio::Mixer::AudioPlaybackFailed>(&pushPlaybackFailed);
    lua::ClassBuilder<Voice>(L).property("id", &lua::Binding::native<&getVoiceId>).property("volume", &lua::Binding::native<&getVoiceVolume>, &lua::Binding::native<&setVoiceVolume>).property("pitch", &lua::Binding::native<&getVoicePitch>, &lua::Binding::native<&setVoicePitch>).property("pan", &lua::Binding::native<&getVoicePan>, &lua::Binding::native<&setVoicePan>).property("lowFrequencySend", &lua::Binding::native<&getVoiceLowFrequencySend>, &lua::Binding::native<&setVoiceLowFrequencySend>).property("occlusion", &lua::Binding::native<&getVoiceOcclusion>, &lua::Binding::native<&setVoiceOcclusion>).property("bus", &lua::Binding::native<&getVoiceBus>, &lua::Binding::native<&setVoiceBus>).property("panningModel", &lua::Binding::native<&getVoicePanningModel>, &lua::Binding::native<&setVoicePanningModel>).property("position", &lua::Binding::native<&getVoicePosition>, &lua::Binding::native<&setVoicePosition>).property("emitter", &lua::Binding::native<&getVoiceEmitter>, &lua::Binding::native<&setVoiceEmitter>).property("cursor", &lua::Binding::native<&getVoiceCursor>, &lua::Binding::native<&setVoiceCursor>).property("paused", &lua::Binding::native<&isVoicePaused>).property("active", &lua::Binding::native<&isVoiceActive>).property("processMode", &lua::Binding::native<&getVoiceProcessMode>).property("spatialMix", &lua::Binding::native<&getVoiceSpatialMix>).property("effects", &lua::Binding::native<&getVoiceEffects>).function("stop", &lua::Binding::native<&stopVoice>).function("pause", &lua::Binding::native<&pauseVoice>).function("resume", &lua::Binding::native<&resumeVoice>).function("send", &lua::Binding::native<&getVoiceSend>).function("setSend", &lua::Binding::native<&setVoiceSend>).function("addEffect", &lua::Binding::native<&addVoiceEffect>).function("removeEffect", &lua::Binding::native<&removeVoiceEffect>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Voice>>).install();
    EffectBinding::install(L);
    HrtfSetBinding::install(L);
    TapBinding::install(L);
    CaptureBinding::install(L);
    ZoneBinding::install(L);
    AudioStreamBinding::install(L);
    lua::Binding::preload(L, "haylen.audio", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::audio
