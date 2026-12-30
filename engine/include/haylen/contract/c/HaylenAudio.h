// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `d6670e87f3a068171d53e9873c10d68e787f4f680b4b63cc5da9674ae820761a`.
#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/contract/c/HaylenIo.h"
#include "haylen/contract/c/HaylenPlatform.h"

#ifdef __cplusplus
extern "C" {
#endif

// The audio of the engine, which the built-in plugin `haylen.audio` provides: the mixer that every sound, video and theme of an app plays through, its voices, buses, effects, listener and spatializer, the sounds and the streams that it reads, and the decoders of sound files.

// What a sound holds.
typedef struct HaylenAudioSoundInfo {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
    uint64_t frames;
    bool streamed;
} HaylenAudioSoundInfo;

// The id of the type of `HaylenAudioSoundInfo`, the hash of `haylen.audio.Sound.Info`.
static const uint64_t HAYLEN_AUDIO_SOUND_INFO_TYPE = 0xE72142C482C475C9ULL;

// What a stream decodes.
typedef struct HaylenAudioSoundStreamFormat {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
    uint64_t frames;
} HaylenAudioSoundStreamFormat;

// The id of the type of `HaylenAudioSoundStreamFormat`, the hash of `haylen.audio.SoundStream.Format`.
static const uint64_t HAYLEN_AUDIO_SOUND_STREAM_FORMAT_TYPE = 0x832C7C382ED2098EULL;

// One extension of the files of the format.
typedef struct HaylenAudioDecoderExtension {
    HaylenStruct header;
    HaylenString text;
} HaylenAudioDecoderExtension;

// The id of the type of `HaylenAudioDecoderExtension`, the hash of `haylen.audio.Decoder.Extension`.
static const uint64_t HAYLEN_AUDIO_DECODER_EXTENSION_TYPE = 0xD010BBBA4FC008D5ULL;

// The format of the frames that an effect processes.
typedef struct HaylenAudioEffectFormat {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
    uint32_t maxFrames;
} HaylenAudioEffectFormat;

// The id of the type of `HaylenAudioEffectFormat`, the hash of `haylen.audio.Effect.Format`.
static const uint64_t HAYLEN_AUDIO_EFFECT_FORMAT_TYPE = 0x5E44E860DBD3BDC8ULL;

// The space that a positional voice lives in, which picks its settings in the mixer and how it pans.
enum HaylenAudioSpatializerSpace { HAYLEN_AUDIO_SPATIALIZER_SPACE_PLANE = 0, HAYLEN_AUDIO_SPATIALIZER_SPACE_WORLD = 1 };

// How a positional voice fades between the minimum and the maximum distance of its space.
enum HaylenAudioSpatializerDistanceModel { HAYLEN_AUDIO_SPATIALIZER_DISTANCE_MODEL_LINEAR = 0, HAYLEN_AUDIO_SPATIALIZER_DISTANCE_MODEL_INVERSE = 1, HAYLEN_AUDIO_SPATIALIZER_DISTANCE_MODEL_EXPONENTIAL = 2 };

// The cone of a source that sounds louder in front of it, with its angles in radians from one side of the cone to the other.
typedef struct HaylenAudioSpatializerCone {
    HaylenStruct header;
    float innerAngle;
    float outerAngle;
    float outerGain;
    float outerHighGain;
} HaylenAudioSpatializerCone;

// The id of the type of `HaylenAudioSpatializerCone`, the hash of `haylen.audio.Spatializer.Cone`.
static const uint64_t HAYLEN_AUDIO_SPATIALIZER_CONE_TYPE = 0x0BD70AFD1406CFEBULL;

// How one voice fades with its distance from the listener in place of the settings of its space.
typedef struct HaylenAudioSpatializerFalloff {
    HaylenStruct header;
    uint32_t model;
    float minDistance;
    float maxDistance;
    float rolloff;
} HaylenAudioSpatializerFalloff;

// The id of the type of `HaylenAudioSpatializerFalloff`, the hash of `haylen.audio.Spatializer.Falloff`.
static const uint64_t HAYLEN_AUDIO_SPATIALIZER_FALLOFF_TYPE = 0x4A402CE1D1626D46ULL;

// The place that a positional voice sounds from.
typedef struct HaylenAudioSpatializerEmitter {
    HaylenStruct header;
    uint32_t space;
    HaylenVec3 position;
    bool measuresVelocity;
    HaylenVec3 velocity;
    HaylenVec3 direction;
    HaylenAudioSpatializerCone cone;
    bool ownFalloff;
    HaylenAudioSpatializerFalloff falloff;
} HaylenAudioSpatializerEmitter;

// The id of the type of `HaylenAudioSpatializerEmitter`, the hash of `haylen.audio.Spatializer.Emitter`.
static const uint64_t HAYLEN_AUDIO_SPATIALIZER_EMITTER_TYPE = 0x45C71D418BF3EDD6ULL;

// The point of the world that hears positional voices, in the units of the world.
typedef struct HaylenAudioSpatializerListener {
    HaylenStruct header;
    HaylenVec3 position;
    HaylenVec3 forward;
    HaylenVec3 up;
    HaylenVec3 velocity;
} HaylenAudioSpatializerListener;

// The id of the type of `HaylenAudioSpatializerListener`, the hash of `haylen.audio.Spatializer.Listener`.
static const uint64_t HAYLEN_AUDIO_SPATIALIZER_LISTENER_TYPE = 0xF03DEBC92AB09620ULL;

// How the positional voices of one space fade, pan and shift in pitch with their place relative to the listener, in the units of that space.
typedef struct HaylenAudioSpatializerSpatialization {
    HaylenStruct header;
    uint32_t model;
    float minDistance;
    float maxDistance;
    float rolloff;
    float panDistance;
    float doppler;
    float speedOfSound;
    float airAbsorption;
} HaylenAudioSpatializerSpatialization;

// The id of the type of `HaylenAudioSpatializerSpatialization`, the hash of `haylen.audio.Spatializer.Spatialization`.
static const uint64_t HAYLEN_AUDIO_SPATIALIZER_SPATIALIZATION_TYPE = 0xF2D05FBB83C73300ULL;

// What the mix applies to a positional voice on top of its own volume, pan and pitch.
typedef struct HaylenAudioSpatializerSpatialMix {
    HaylenStruct header;
    float gain;
    float pan;
    float pitch;
    float highGain;
    float azimuth;
    float spread;
    float elevation;
    float distance;
    float farEarGain;
} HaylenAudioSpatializerSpatialMix;

// The id of the type of `HaylenAudioSpatializerSpatialMix`, the hash of `haylen.audio.Spatializer.SpatialMix`.
static const uint64_t HAYLEN_AUDIO_SPATIALIZER_SPATIAL_MIX_TYPE = 0xA2B87C7100F2BD8EULL;

// The format of the frames of a tap.
typedef struct HaylenAudioTapFormat {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
} HaylenAudioTapFormat;

// The id of the type of `HaylenAudioTapFormat`, the hash of `haylen.audio.Tap.Format`.
static const uint64_t HAYLEN_AUDIO_TAP_FORMAT_TYPE = 0x01DE3AD68A5F297CULL;

// What a playback plays, which the engine converts the mix to when it differs from the request, and the periods it keeps ahead of the speakers, which give the latency that apps read.
typedef struct HaylenAudioPlaybackFormat {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
    uint32_t periodFrames;
    uint32_t periods;
} HaylenAudioPlaybackFormat;

// The id of the type of `HaylenAudioPlaybackFormat`, the hash of `haylen.audio.Playback.Format`.
static const uint64_t HAYLEN_AUDIO_PLAYBACK_FORMAT_TYPE = 0xE5523B121F6A5E90ULL;

// Why a recording stopped working.
typedef struct HaylenAudioRecordingFailure {
    HaylenStruct header;
    HaylenString code;
    HaylenString message;
} HaylenAudioRecordingFailure;

// The id of the type of `HaylenAudioRecordingFailure`, the hash of `haylen.audio.Recording.Failure`.
static const uint64_t HAYLEN_AUDIO_RECORDING_FAILURE_TYPE = 0x9D82549036DBC2E5ULL;

// What a recording writes into its sink.
typedef struct HaylenAudioRecordingFormat {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
} HaylenAudioRecordingFormat;

// The id of the type of `HaylenAudioRecordingFormat`, the hash of `haylen.audio.Recording.Format`.
static const uint64_t HAYLEN_AUDIO_RECORDING_FORMAT_TYPE = 0x020F66F518064EEEULL;

// How a positional voice sounds from its place.
enum HaylenAudioMixerPanningModel { HAYLEN_AUDIO_MIXER_PANNING_MODEL_INHERIT = 0, HAYLEN_AUDIO_MIXER_PANNING_MODEL_AUTO = 1, HAYLEN_AUDIO_MIXER_PANNING_MODEL_SPEAKERS = 2, HAYLEN_AUDIO_MIXER_PANNING_MODEL_HRTF = 3 };

// What the output of the mixer does.
enum HaylenAudioMixerOutputState { HAYLEN_AUDIO_MIXER_OUTPUT_STATE_RUNNING = 0, HAYLEN_AUDIO_MIXER_OUTPUT_STATE_LOCKED = 1, HAYLEN_AUDIO_MIXER_OUTPUT_STATE_SUSPENDED = 2, HAYLEN_AUDIO_MIXER_OUTPUT_STATE_UNAVAILABLE = 3 };

// Which voice of a sound a play beyond its limit of voices stops.
enum HaylenAudioMixerSteal { HAYLEN_AUDIO_MIXER_STEAL_OLDEST = 0, HAYLEN_AUDIO_MIXER_STEAL_QUIETEST = 1, HAYLEN_AUDIO_MIXER_STEAL_NONE = 2 };

// Whether the voices of a bus hold the audio session of the app while they play.
enum HaylenAudioMixerBusSession { HAYLEN_AUDIO_MIXER_BUS_SESSION_HOLD = 0, HAYLEN_AUDIO_MIXER_BUS_SESSION_LEAVE = 1 };

// The shape of the area of a zone.
enum HaylenAudioMixerZoneShape { HAYLEN_AUDIO_MIXER_ZONE_SHAPE_BOX = 0, HAYLEN_AUDIO_MIXER_ZONE_SHAPE_SPHERE = 1 };

// The speaker that a channel of the mix plays to.
enum HaylenAudioMixerSpeaker { HAYLEN_AUDIO_MIXER_SPEAKER_MONO = 0, HAYLEN_AUDIO_MIXER_SPEAKER_FRONT_LEFT = 1, HAYLEN_AUDIO_MIXER_SPEAKER_FRONT_RIGHT = 2, HAYLEN_AUDIO_MIXER_SPEAKER_FRONT_CENTER = 3, HAYLEN_AUDIO_MIXER_SPEAKER_LOW_FREQUENCY = 4, HAYLEN_AUDIO_MIXER_SPEAKER_BACK_LEFT = 5, HAYLEN_AUDIO_MIXER_SPEAKER_BACK_RIGHT = 6, HAYLEN_AUDIO_MIXER_SPEAKER_BACK_CENTER = 7, HAYLEN_AUDIO_MIXER_SPEAKER_SIDE_LEFT = 8, HAYLEN_AUDIO_MIXER_SPEAKER_SIDE_RIGHT = 9, HAYLEN_AUDIO_MIXER_SPEAKER_OTHER = 10 };

// What a tap hears and holds.
typedef struct HaylenAudioMixerTapOptions {
    HaylenStruct header;
    uint32_t capacityFrames;
    HaylenHandle bus;
} HaylenAudioMixerTapOptions;

// The id of the type of `HaylenAudioMixerTapOptions`, the hash of `haylen.audio.Mixer.TapOptions`.
static const uint64_t HAYLEN_AUDIO_MIXER_TAP_OPTIONS_TYPE = 0x7EA63B6216455F72ULL;

// How a voice plays.
typedef struct HaylenAudioMixerPlayOptions {
    HaylenStruct header;
    HaylenHandle bus;
    float volume;
    float pitch;
    float pitchVariation;
    float pan;
    float lowFrequencySend;
    bool loop;
    float fadeIn;
    float startAt;
    bool positional;
    HaylenAudioSpatializerEmitter emitter;
    uint32_t processMode;
    const HaylenObject* effects;
    size_t effectsCount;
    uint32_t priority;
    float loopStart;
    float loopEnd;
    uint32_t panningModel;
} HaylenAudioMixerPlayOptions;

// The id of the type of `HaylenAudioMixerPlayOptions`, the hash of `haylen.audio.Mixer.PlayOptions`.
static const uint64_t HAYLEN_AUDIO_MIXER_PLAY_OPTIONS_TYPE = 0x47965FE0FF25E209ULL;

// How a music track plays.
typedef struct HaylenAudioMixerMusicOptions {
    HaylenStruct header;
    HaylenHandle bus;
    float volume;
    float fade;
    bool loop;
    float startAt;
    float loopStart;
    float loopEnd;
} HaylenAudioMixerMusicOptions;

// The id of the type of `HaylenAudioMixerMusicOptions`, the hash of `haylen.audio.Mixer.MusicOptions`.
static const uint64_t HAYLEN_AUDIO_MIXER_MUSIC_OPTIONS_TYPE = 0xEBA0741932B4B7E8ULL;

// The voices that one sound plays at once and the seconds of app time between two of its plays, which a limit of no voices and no cooldown removes.
typedef struct HaylenAudioMixerLimit {
    HaylenStruct header;
    uint32_t voices;
    float cooldown;
    uint32_t steal;
} HaylenAudioMixerLimit;

// The id of the type of `HaylenAudioMixerLimit`, the hash of `haylen.audio.Mixer.Limit`.
static const uint64_t HAYLEN_AUDIO_MIXER_LIMIT_TYPE = 0xBC722C7734826146ULL;

// What lies between a positional voice and the listener, such as a wall or a door, each share from 0 to 1. The direct share lowers the voice and muffles its highs more, so 1 silences what the listener hears straight from it, and the reverb share lowers its sends to the buses of rooms.
typedef struct HaylenAudioMixerOcclusion {
    HaylenStruct header;
    float direct;
    float reverb;
} HaylenAudioMixerOcclusion;

// The id of the type of `HaylenAudioMixerOcclusion`, the hash of `haylen.audio.Mixer.Occlusion`.
static const uint64_t HAYLEN_AUDIO_MIXER_OCCLUSION_TYPE = 0xC51CCB7CCDA4201CULL;

// An area of one space that changes the positional voices inside it, such as a cave or a hall, by routing them to its bus, sending them to its reverb bus, or both.
typedef struct HaylenAudioMixerZone {
    HaylenStruct header;
    uint32_t space;
    uint32_t shape;
    HaylenVec3 center;
    HaylenVec3 halfExtents;
    float radius;
    HaylenQuat rotation;
    float blend;
    HaylenHandle bus;
    HaylenHandle reverbBus;
    float send;
    int32_t priority;
} HaylenAudioMixerZone;

// The id of the type of `HaylenAudioMixerZone`, the hash of `haylen.audio.Mixer.Zone`.
static const uint64_t HAYLEN_AUDIO_MIXER_ZONE_TYPE = 0x467ADCAFD70328D1ULL;

// How a bus is made.
typedef struct HaylenAudioMixerBusOptions {
    HaylenStruct header;
    HaylenString name;
    HaylenHandle parent;
} HaylenAudioMixerBusOptions;

// The id of the type of `HaylenAudioMixerBusOptions`, the hash of `haylen.audio.Mixer.BusOptions`.
static const uint64_t HAYLEN_AUDIO_MIXER_BUS_OPTIONS_TYPE = 0x6E9DC8598020EDDFULL;

// One effect of a chain of effects.
typedef struct HaylenAudioMixerEffectEntry {
    HaylenStruct header;
    HaylenObject effect;
} HaylenAudioMixerEffectEntry;

// The id of the type of `HaylenAudioMixerEffectEntry`, the hash of `haylen.audio.Mixer.EffectEntry`.
static const uint64_t HAYLEN_AUDIO_MIXER_EFFECT_ENTRY_TYPE = 0x407315FFF6869206ULL;

// What a bus plays now.
typedef struct HaylenAudioMixerBusStats {
    HaylenStruct header;
    HaylenHandle bus;
    HaylenString name;
    uint32_t voices;
    uint32_t playing;
    uint32_t paused;
    bool processing;
} HaylenAudioMixerBusStats;

// The id of the type of `HaylenAudioMixerBusStats`, the hash of `haylen.audio.Mixer.BusStats`.
static const uint64_t HAYLEN_AUDIO_MIXER_BUS_STATS_TYPE = 0x84A02C8435A553C6ULL;

// The format of the mix.
typedef struct HaylenAudioMixerFormat {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
} HaylenAudioMixerFormat;

// The id of the type of `HaylenAudioMixerFormat`, the hash of `haylen.audio.Mixer.Format`.
static const uint64_t HAYLEN_AUDIO_MIXER_FORMAT_TYPE = 0xFD9D2CB6372FC9E4ULL;

// The effect to make.
typedef struct HaylenAudioEffectsOptions {
    HaylenStruct header;
    HaylenString kind;
    HaylenVariant values;
} HaylenAudioEffectsOptions;

// The id of the type of `HaylenAudioEffectsOptions`, the hash of `haylen.audio.Effects.Options`.
static const uint64_t HAYLEN_AUDIO_EFFECTS_OPTIONS_TYPE = 0x78AEAB31C0F898BCULL;

// How a sound opens.
typedef struct HaylenAudioSoundsOptions {
    HaylenStruct header;
    HaylenString name;
    bool streamed;
} HaylenAudioSoundsOptions;

// The id of the type of `HaylenAudioSoundsOptions`, the hash of `haylen.audio.Sounds.Options`.
static const uint64_t HAYLEN_AUDIO_SOUNDS_OPTIONS_TYPE = 0x4B7AF1C203C88E1AULL;

// What the mixer of the app does while a request lasts.
enum HaylenAudioSessionYield { HAYLEN_AUDIO_SESSION_YIELD_NONE = 0, HAYLEN_AUDIO_SESSION_YIELD_DUCK = 1, HAYLEN_AUDIO_SESSION_YIELD_PAUSE = 2 };

// What an owner needs of the audio session while its request lasts.
typedef struct HaylenAudioSessionRequest {
    HaylenStruct header;
    uint32_t category;
    bool mixWithOthers;
    bool record;
    bool voice;
    uint32_t yield;
} HaylenAudioSessionRequest;

// The id of the type of `HaylenAudioSessionRequest`, the hash of `haylen.audio.Session.Request`.
static const uint64_t HAYLEN_AUDIO_SESSION_REQUEST_TYPE = 0x90CD4BA8A28B3DD5ULL;

// The session that the requests combine into changed, in the frame that it changed, after the session of the system took it.
typedef struct HaylenAudioSessionAudioSessionChanged {
    HaylenStruct header;
    bool active;
    HaylenString category;
    bool record;
    bool voice;
    bool mixWithOthers;
    HaylenString yield;
} HaylenAudioSessionAudioSessionChanged;

// The id of the type of `HaylenAudioSessionAudioSessionChanged`, the hash of `haylen.audio.Session.AudioSessionChanged`.
static const uint64_t HAYLEN_AUDIO_SESSION_AUDIO_SESSION_CHANGED_TYPE = 0x6BC96AB1E892F60EULL;

// The name of the type of `HaylenAudioSessionAudioSessionChanged` in the type registry, by which plugins hear the event and scripts hear it with a lowercase first letter.
static const char HAYLEN_AUDIO_SESSION_AUDIO_SESSION_CHANGED_NAME[] = "AudioSessionChanged";

// How an output trades its delay for its power.
enum HaylenAudioOutputLatency { HAYLEN_AUDIO_OUTPUT_LATENCY_LOW = 0, HAYLEN_AUDIO_OUTPUT_LATENCY_BALANCED = 1, HAYLEN_AUDIO_OUTPUT_LATENCY_POWER_SAVING = 2 };

// The output that the mixer asks for.
typedef struct HaylenAudioOutputRequest {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
    uint32_t latency;
} HaylenAudioOutputRequest;

// The id of the type of `HaylenAudioOutputRequest`, the hash of `haylen.audio.Output.Request`.
static const uint64_t HAYLEN_AUDIO_OUTPUT_REQUEST_TYPE = 0x05855898F8BCD47CULL;

// What the input does to the samples before it writes them.
enum HaylenAudioInputProcessing { HAYLEN_AUDIO_INPUT_PROCESSING_NONE = 0, HAYLEN_AUDIO_INPUT_PROCESSING_VOICE = 1 };

// The recording that the app asks for.
typedef struct HaylenAudioInputRequest {
    HaylenStruct header;
    uint32_t sampleRate;
    uint32_t channels;
    uint32_t processing;
} HaylenAudioInputRequest;

// The id of the type of `HaylenAudioInputRequest`, the hash of `haylen.audio.Input.Request`.
static const uint64_t HAYLEN_AUDIO_INPUT_REQUEST_TYPE = 0xDF2F06A7BFBCF495ULL;

// Audio that the mixer plays, such as a sound that the engine decoded or streams from a file, or the audio of a plugin, which a mixer of a plugin reads through `open` and the built-in mixer plays as it plays a streamed sound.
typedef struct HaylenAudioSoundTable {
    // Returns what the sound holds.
    void (*getInfo)(void* self, HaylenAudioSoundInfo* result);
    // Opens a stream that reads the frames of the sound from its start, which one thread at a time reads.
    HaylenResult (*open)(void* self, HaylenObject* result, HaylenError* error);
    // Returns another reference to the sound, such as the one that the mixer keeps while a voice plays it.
    HaylenResult (*share)(void* self, HaylenObject* result, HaylenError* error);
    // Lets go of one reference to the sound.
    void (*release)(void* self);
} HaylenAudioSoundTable;

// Frames of a sound or a file that decode one block after another into 32-bit floats interleaved by channel, in the channels and the sample rate of the sound, which one thread at a time reads.
typedef struct HaylenAudioSoundStreamTable {
    // Returns what the stream decodes.
    void (*getFormat)(void* self, HaylenAudioSoundStreamFormat* result);
    // Decodes the next frames into the view, which holds whole frames of 32-bit floats, and returns how many frames it decoded, fewer than the view holds only where the stream ends or its data stops decoding.
    HaylenResult (*read)(void* self, varn_dataview* target, uint64_t* result, HaylenError* error);
    // Moves the stream to a frame.
    HaylenResult (*seek)(void* self, uint64_t frame, HaylenError* error);
    // Closes the stream.
    void (*release)(void* self);
} HaylenAudioSoundStreamTable;

// Decodes the files of one sound format, such as a format that a plugin adds or reads in its own way, which `Decoders` holds. Any thread calls a decoder, so it keeps no state of a file, and each file that it opens gets a stream of its own.
typedef struct HaylenAudioDecoderTable {
    // Writes the extensions of the files of the format into the sink.
    void (*listExtensions)(void* self, HaylenSink extensions);
    // Tells from the first bytes of a file whether it belongs to the format, reading only what that needs.
    HaylenResult (*recognizes)(void* self, HaylenObject file, bool* result, HaylenError* error);
    // Opens a file that the decoder recognized and reads its header, failing with `failed` when its data does not decode.
    HaylenResult (*open)(void* self, HaylenObject file, HaylenObject* result, HaylenError* error);
} HaylenAudioDecoderTable;

// Processes the sound of one voice or one bus inside the mixer, such as an effect that a plugin writes. The mixer prepares it on the frame thread each time it joins a voice or a bus, and processes it on the thread that mixes, where it neither allocates nor locks.
typedef struct HaylenAudioEffectTable {
    // Prepares the effect for the format of the mixer and clears what it holds from earlier input.
    HaylenResult (*prepare)(void* self, const HaylenAudioEffectFormat* format, HaylenError* error);
    // Processes interleaved frames of 32-bit floats, at most the `maxFrames` of the format that prepared the effect, and returns the processed frames, as many as the input holds, which stay valid until the next call.
    HaylenBytes (*process)(void* self, HaylenBytes input, uint32_t frames);
    // Returns how many seconds the effect keeps sounding after its input falls silent, which is how long a finished voice lets its effects ring out.
    float (*getTail)(void* self);
    // Lets go of the effect, which the mixer calls once no voice or bus processes it.
    void (*release)(void* self);
} HaylenAudioEffectTable;

// Turns the place of a positional voice relative to the listener into what the mix applies to it, such as the spatializer of a plugin that models a room, which the mixer asks on the frame thread whenever a voice moves or a setting changes and once in every update.
typedef struct HaylenAudioSpatializerTable {
    // Returns how the listener hears the emitter with the settings of its space, where the velocity is the one that the emitter gives or the one that the mixer measured.
    HaylenResult (*spatialize)(void* self, const HaylenAudioSpatializerListener* listener, const HaylenAudioSpatializerEmitter* emitter, HaylenVec3 velocity, const HaylenAudioSpatializerSpatialization* settings, HaylenAudioSpatializerSpatialMix* result, HaylenError* error);
} HaylenAudioSpatializerTable;

// A tap on the mix as it leaves for the output, or on one bus of the mixer after its effects, which hears each block at the sample rate and in the channels of the mixer, such as to record the sound of the app, to draw its music or to send it to a plugin. The mix never waits for a tap and drops what does not fit.
typedef struct HaylenAudioTapTable {
    // Moves the oldest frames that wait into the view, interleaved 32-bit floats in whole frames, and returns how many frames it moved.
    uint64_t (*read)(void* self, varn_dataview* target);
    // Returns the frames that the mix dropped because the tap was full.
    uint64_t (*getDroppedFrames)(void* self);
    // Returns the sample rate and the channels of the frames that the tap moves, which are those of the mix when the tap opened.
    void (*getFormat)(void* self, HaylenAudioTapFormat* result);
    // Returns how many frames wait for the next read.
    uint64_t (*getAvailableFrames)(void* self);
    // Returns whether the mixer still feeds the tap, which it stops doing once the tap is released, its bus is removed or the mix changes its layout.
    bool (*isOpen)(void* self);
    // Closes the tap, which the mixer feeds no more.
    void (*release)(void* self);
} HaylenAudioTapTable;

// One opening of the audio output, which the mixer starts and stops and releases when it closes the output. The start and the stop never fail, and a playback that stops working after it opened says why through `getFailure`, which the frame thread asks once per frame.
typedef struct HaylenAudioPlaybackTable {
    // Returns what the playback plays.
    void (*getFormat)(void* self, HaylenAudioPlaybackFormat* result);
    // Starts reading the mix.
    void (*start)(void* self);
    // Stops reading the mix, which no call of the playback reads after it returns.
    void (*stop)(void* self);
    // Returns whether the playback waits for the person before it plays, where the platform keeps sound locked until a gesture.
    // The pointer may be null. The sound plays as soon as the output starts.
    bool (*isLocked)(void* self);
    // Returns the sentence that says why the playback stopped working, which leaves the app without sound until the output opens again.
    // The pointer may be null. The output counts as working.
    HaylenString (*getFailure)(void* self);
    // Returns whether the system holds the sound of the playback now, such as for a phone call or an alarm, which the frame thread asks once per frame. The mixer pauses every voice once the answer turns true and resumes them once it turns false, as it does for an interruption of an output of the system.
    // The pointer may be null. The system never takes the sound of the playback away, or the platform reports its interruptions itself.
    bool (*isInterrupted)(void* self);
    // Returns whether the mixer may stop the playback once the app played no sound for some seconds, and start it again with the next sound or the next input of the person, which saves the power of the output. A playback that starts only inside an input of the person, such as the one of a page, answers false.
    // The pointer may be null. The playback plays until the app goes to the background or closes it.
    bool (*canRest)(void* self);
    // Closes the playback, which reads the mix no more.
    void (*release)(void* self);
} HaylenAudioPlaybackTable;

// The mix of the engine, which a playback of the audio output reads between its start and its stop from the one thread it plays on, such as the audio thread of the system or the run loop of a platform without threads. The engine keeps it until the playback that reads it is released.
typedef struct HaylenAudioMixTable {
    // Mixes the next frames, at most the `periodFrames` of the format of the playback, and returns them as interleaved 32-bit floats in that format with the front left and front right channels first. The samples stay valid until the next call, and the call allocates nothing.
    HaylenBytes (*render)(void* self, uint32_t frames);
} HaylenAudioMixTable;

// One opening of the audio input, which the engine starts once it read its format and stops and releases when the app closes the input. The start and the stop never fail, and a recording that stops working after it opened says why through `getFailure`.
typedef struct HaylenAudioRecordingTable {
    // Returns what the recording writes, the request where the input takes it and its own rate and channels otherwise.
    void (*getFormat)(void* self, HaylenAudioRecordingFormat* result);
    // Starts writing the samples of the input into the sink.
    void (*start)(void* self);
    // Stops writing into the sink, which no call of the recording writes into after it returns.
    void (*stop)(void* self);
    // Returns why the recording stopped working, such as a microphone that the person unplugged or a permission that the person took back.
    void (*getFailure)(void* self, HaylenAudioRecordingFailure* result);
    // Closes the recording, which writes into its sink no more.
    void (*release)(void* self);
} HaylenAudioRecordingTable;

// Where a recording of the audio input writes its samples, which the engine keeps until the recording that writes into it is released.
typedef struct HaylenAudioSinkTable {
    // Writes frames of interleaved 32-bit float samples in the format of the recording from the one thread that records, and drops the frames that do not fit while the app reads behind. The call allocates nothing.
    uint64_t (*write)(void* self, HaylenBytes samples);
} HaylenAudioSinkTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioMixerTable`.
static const char HAYLEN_AUDIO_MIXER_SERVICE[] = "haylen.audio.Mixer";

// The mixer of an app, which every sound, video and theme plays through, so a plugin that provides it with a mixer of its own, such as one that mixes through another audio library, keeps every part of the engine and `haylen.audio` playing. The buses `master`, `music`, `sfx`, `ui` and `ambience` exist from the start, and a call with a voice that already ended changes nothing and answers what an ended voice has.
typedef struct HaylenAudioMixerTable {
    // Starts a voice of a sound. When every voice is busy, the voice that is not music with the lowest priority stops to make room, and the limit of the sound may stop one of its own voices or start nothing, which answers a voice that already ended.
    HaylenResult (*play)(void* self, HaylenObject sound, const HaylenAudioMixerPlayOptions* options, HaylenHandle* result, HaylenError* error);
    // Plays one music track at a time, crossfading from the track before, and returns its voice. Asking for the track that plays keeps its voice and only changes its volume.
    HaylenResult (*playMusic)(void* self, HaylenObject sound, const HaylenAudioMixerMusicOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns the music track that plays, failing with `notFound` while none plays.
    HaylenResult (*getMusic)(void* self, HaylenObject* result, HaylenError* error);
    // Starts a voice of a live stream, such as the sound of a video or the samples that a script or a plugin pushes, which never ends by itself and plays until it is stopped. A read of the stream that returns fewer frames than the view holds means that the rest has not arrived yet, so the voice plays silence for them and reads again, and the voice never seeks the stream.
    HaylenResult (*playStream)(void* self, HaylenObject stream, const HaylenAudioMixerPlayOptions* options, HaylenHandle* result, HaylenError* error);
    // Fades the music track out and stops it.
    HaylenResult (*stopMusic)(void* self, float fadeOut, HaylenError* error);
    // Stops a voice, which counts as ended from the call on, while its sound still fades out.
    HaylenResult (*stop)(void* self, HaylenHandle voice, float fadeOut, HaylenError* error);
    // Fades every voice out and stops it.
    HaylenResult (*stopAll)(void* self, float fadeOut, HaylenError* error);
    // Pauses a voice for the app, which stays paused when a pause of the engine or of every voice ends.
    void (*pause)(void* self, HaylenHandle voice);
    // Resumes a voice that the app paused.
    void (*resume)(void* self, HaylenHandle voice);
    // Returns whether the app paused a voice.
    bool (*isPaused)(void* self, HaylenHandle voice);
    // Returns whether a voice plays or is paused, which a stopped voice is not, even while it fades out.
    bool (*isActive)(void* self, HaylenHandle voice);
    // Returns the process mode of a voice, `inherit` for a voice that ended.
    uint32_t (*getProcessMode)(void* self, HaylenHandle voice);
    // Sets the volume of a voice.
    HaylenResult (*setVolume)(void* self, HaylenHandle voice, float volume, HaylenError* error);
    // Returns the volume of a voice.
    float (*getVolume)(void* self, HaylenHandle voice);
    // Sets the pitch of a voice.
    HaylenResult (*setPitch)(void* self, HaylenHandle voice, float pitch, HaylenError* error);
    // Returns the pitch of a voice.
    float (*getPitch)(void* self, HaylenHandle voice);
    // Sets the pan of a voice.
    HaylenResult (*setPan)(void* self, HaylenHandle voice, float pan, HaylenError* error);
    // Returns the pan of a voice.
    float (*getPan)(void* self, HaylenHandle voice);
    // Sets the share of a voice that the low-frequency channel plays.
    HaylenResult (*setLowFrequencySend)(void* self, HaylenHandle voice, float send, HaylenError* error);
    // Returns the share of a voice that the low-frequency channel plays.
    float (*getLowFrequencySend)(void* self, HaylenHandle voice);
    // Gives a voice its emitter, which makes it positional.
    HaylenResult (*setEmitter)(void* self, HaylenHandle voice, const HaylenAudioSpatializerEmitter* emitter, HaylenError* error);
    // Returns the emitter of a positional voice, failing with `notFound` for a voice that is not positional.
    HaylenResult (*getEmitter)(void* self, HaylenHandle voice, HaylenAudioSpatializerEmitter* result, HaylenError* error);
    // Sets how a positional voice sounds from its place.
    void (*setPanningModel)(void* self, HaylenHandle voice, uint32_t model);
    // Returns how a positional voice sounds from its place.
    uint32_t (*getPanningModel)(void* self, HaylenHandle voice);
    // Returns what the spatializer gave a positional voice when it last placed it, failing with `notFound` for a voice that is not positional.
    HaylenResult (*getSpatialMix)(void* self, HaylenHandle voice, HaylenAudioSpatializerSpatialMix* result, HaylenError* error);
    // Moves the playback of a voice to a time, kept between 0 and the length of its sound, failing with `invalid` for a voice of a live stream.
    HaylenResult (*setTime)(void* self, HaylenHandle voice, float seconds, HaylenError* error);
    // Returns the time in seconds that a voice plays.
    double (*getTime)(void* self, HaylenHandle voice);
    // Adds an effect at the end of the chain of a voice.
    HaylenResult (*addEffect)(void* self, HaylenHandle voice, HaylenObject effect, HaylenError* error);
    // Takes an effect out of the chain of a voice.
    HaylenResult (*removeEffect)(void* self, HaylenHandle voice, HaylenObject effect, HaylenError* error);
    // Writes the effects of the chain of a voice into the sink in the order they process it, none for a voice that ended.
    HaylenResult (*listEffects)(void* self, HaylenHandle voice, HaylenSink effects, HaylenError* error);
    // Sets what lies between a positional voice and the listener.
    HaylenResult (*setOcclusion)(void* self, HaylenHandle voice, const HaylenAudioMixerOcclusion* occlusion, HaylenError* error);
    // Returns what lies between a voice and the listener, nothing for a voice that ended.
    void (*getOcclusion)(void* self, HaylenHandle voice, HaylenAudioMixerOcclusion* result);
    // Sends a share of a voice after its effects to another bus too, such as a bus with a reverb, where a level of 0 takes the send away.
    HaylenResult (*setSend)(void* self, HaylenHandle voice, HaylenHandle bus, float level, HaylenError* error);
    // Returns the level that a voice sends to a bus, 0 without a send.
    HaylenResult (*getSend)(void* self, HaylenHandle voice, HaylenHandle bus, float* result, HaylenError* error);
    // Moves a voice to another bus while it plays, with its effects and sends.
    HaylenResult (*setVoiceBus)(void* self, HaylenHandle voice, HaylenHandle bus, HaylenError* error);
    // Returns the bus that a voice plays on, which a zone may route it to, or 0 for a voice that ended.
    HaylenHandle (*getVoiceBus)(void* self, HaylenHandle voice);
    // Adds a zone that changes the positional voices inside it until its owner ends.
    HaylenResult (*addZone)(void* self, const HaylenAudioMixerZone* zone, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Changes a zone.
    HaylenResult (*setZone)(void* self, HaylenHandle zone, const HaylenAudioMixerZone* value, HaylenError* error);
    // Returns a zone as the mixer holds it, without a bus that left the mixer.
    HaylenResult (*getZone)(void* self, HaylenHandle zone, HaylenAudioMixerZone* result, HaylenError* error);
    // Removes a zone, whose voices go back to their own bus and sends.
    HaylenResult (*removeZone)(void* self, HaylenHandle zone, HaylenError* error);
    // Limits the voices and the plays of a sound.
    HaylenResult (*setLimit)(void* self, HaylenObject sound, const HaylenAudioMixerLimit* limit, HaylenError* error);
    // Returns the limit of a sound, failing with `notFound` for a sound without one.
    HaylenResult (*getLimit)(void* self, HaylenObject sound, HaylenAudioMixerLimit* result, HaylenError* error);
    // Seeds the generator behind the variation of pitch, which makes it repeatable.
    void (*seedVariation)(void* self, uint64_t seed);
    // Counts the voices that play or are paused.
    uint32_t (*getVoiceCount)(void* self);
    // Returns whether any voice plays now, which a paused, stopped or finished voice does not.
    bool (*isPlaying)(void* self);
    // Pauses every voice that exists now for the app, while voices that start later play.
    void (*pauseAll)(void* self);
    // Resumes the voices that `pauseAll` paused.
    void (*resumeAll)(void* self);
    // Holds the plays of sounds, so a play starts nothing and answers a voice that already ended, while the voices that play go on, such as while the snapshots play steps again.
    void (*setHoldingPlays)(void* self, bool holding);
    // Returns whether the plays of sounds are held.
    bool (*isHoldingPlays)(void* self);
    // Adds a bus under its parent until its owner ends and returns it, failing with `invalid` for an empty name or a name that another bus has. A bus may take the name of one whose owner is retiring, with its volume and its mute.
    HaylenResult (*addBus)(void* self, const HaylenAudioMixerBusOptions* options, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a bus with its effects, failing with `invalid` for a bus that every mixer starts with. Its voices and the buses under it go on in its parent, and the sends and the zones that used it lose it, or all of them go to the bus that took its name.
    HaylenResult (*removeBus)(void* self, HaylenHandle bus, HaylenError* error);
    // Returns the bus of a name.
    HaylenResult (*findBus)(void* self, HaylenString name, HaylenHandle* result, HaylenError* error);
    // Returns the name of a bus.
    HaylenResult (*getBusName)(void* self, HaylenHandle bus, HaylenString* result, HaylenError* error);
    // Writes what every bus plays now into the sink, in the order the mixer made them, the buses it starts with first.
    HaylenResult (*readBuses)(void* self, HaylenSink buses, HaylenError* error);
    // Writes the emitter of every positional voice into the sink, the paused voices among them, in the order the mixer holds its voices.
    HaylenResult (*readEmitters)(void* self, HaylenSink emitters, HaylenError* error);
    // Fades the volume of a bus.
    HaylenResult (*setBusVolume)(void* self, HaylenHandle bus, float volume, float fadeSeconds, HaylenError* error);
    // Returns the volume of a bus.
    HaylenResult (*getBusVolume)(void* self, HaylenHandle bus, float* result, HaylenError* error);
    // Mutes a bus.
    HaylenResult (*muteBus)(void* self, HaylenHandle bus, HaylenError* error);
    // Lets a muted bus sound again.
    HaylenResult (*unmuteBus)(void* self, HaylenHandle bus, HaylenError* error);
    // Returns whether a bus is muted.
    HaylenResult (*isBusMuted)(void* self, HaylenHandle bus, bool* result, HaylenError* error);
    // Sets whether the voices of a bus hold the audio session of the app while they play, which every bus does from the start, so a bus whose sounds should never take the speakers from other apps, such as the clicks of the interface, leaves the session to the others. A voice holds the session while it plays and its bus and every bus above it hold the session.
    HaylenResult (*setBusSession)(void* self, HaylenHandle bus, uint32_t session, HaylenError* error);
    // Returns whether the voices of a bus hold the audio session of the app while they play.
    HaylenResult (*getBusSession)(void* self, HaylenHandle bus, uint32_t* result, HaylenError* error);
    // Returns whether a voice that holds the audio session plays now, which the session of the app follows in every frame.
    bool (*isHoldingSession)(void* self);
    // Sets the process mode that the voices of a bus inherit, where `inherit` takes the mode of the parent bus.
    HaylenResult (*setBusProcessMode)(void* self, HaylenHandle bus, uint32_t mode, HaylenError* error);
    // Returns the process mode of a bus.
    HaylenResult (*getBusProcessMode)(void* self, HaylenHandle bus, uint32_t* result, HaylenError* error);
    // Sets the panning model that the voices of a bus inherit.
    HaylenResult (*setBusPanningModel)(void* self, HaylenHandle bus, uint32_t model, HaylenError* error);
    // Returns the panning model of a bus.
    HaylenResult (*getBusPanningModel)(void* self, HaylenHandle bus, uint32_t* result, HaylenError* error);
    // Adds an effect at the end of the chain of a bus.
    HaylenResult (*addBusEffect)(void* self, HaylenHandle bus, HaylenObject effect, HaylenError* error);
    // Takes an effect out of the chain of a bus.
    HaylenResult (*removeBusEffect)(void* self, HaylenHandle bus, HaylenObject effect, HaylenError* error);
    // Writes the effects of the chain of a bus into the sink in the order they process it.
    HaylenResult (*listBusEffects)(void* self, HaylenHandle bus, HaylenSink effects, HaylenError* error);
    // Places the listener, which places every positional voice for it at once.
    HaylenResult (*setListener)(void* self, const HaylenAudioSpatializerListener* listener, HaylenError* error);
    // Returns the listener.
    void (*getListener)(void* self, HaylenAudioSpatializerListener* result);
    // Moves the listener and every voice and zone of the space `world` to an origin moved by the offset, so each position is smaller by it and nothing sounds different, as the world moves with the origin of a 3D node tree.
    HaylenResult (*shiftOrigin)(void* self, HaylenDVec3 offset, HaylenError* error);
    // Sets how the positional voices of a space sound, which they follow at once.
    HaylenResult (*setSpatialization)(void* self, uint32_t space, const HaylenAudioSpatializerSpatialization* settings, HaylenError* error);
    // Returns how the positional voices of a space sound.
    void (*getSpatialization)(void* self, uint32_t space, HaylenAudioSpatializerSpatialization* result);
    // Places every positional voice with a spatializer, such as the spatializer of a plugin, until its owner ends and the built-in spatializer places them again.
    HaylenResult (*setSpatializer)(void* self, HaylenObject spatializer, HaylenOwner owner, HaylenError* error);
    // Gives the binaural voices that start from then on the responses of a head, in the bytes of a file of the `.hrtf` format at the sample rate of the mixer, or the head that the mixer generates for empty bytes.
    HaylenResult (*setHrtfSet)(void* self, HaylenBytes data, HaylenError* error);
    // Returns the responses of the head that the binaural voices that start take, in the bytes of a file of the `.hrtf` format, or no bytes for the head that the mixer generates.
    HaylenResult (*getHrtfSet)(void* self, HaylenBytes* result, HaylenError* error);
    // Returns whether headphones play the mix, which the voices of the panning model `auto` follow.
    uint32_t (*getHeadphones)(void* self);
    // Returns the format of the mix.
    void (*getFormat)(void* self, HaylenAudioMixerFormat* result);
    // Returns the speaker that a channel of the mix plays to.
    HaylenResult (*getSpeaker)(void* self, uint32_t channel, uint32_t* result, HaylenError* error);
    // Returns whether the mixer plays to an output at all, which a mixer that only keeps time does not.
    bool (*hasDevice)(void* self);
    // Returns whether the mix reaches the output, which it does not while the system opens the output, refuses it or holds it.
    bool (*isOutputAvailable)(void* self);
    // Returns whether the system still opens the output, which it does on a thread of its own when the mixer starts and when an interruption ends.
    bool (*isOutputOpening)(void* self);
    // Returns what the output does.
    uint32_t (*getOutputState)(void* self);
    // Returns the seconds that the buffers of the open output hold between the mix and the speaker, 0 without one.
    float (*getOutputLatency)(void* self);
    // Returns whether the engine silences the output after every bus, while the app state or a cover asks for it.
    bool (*isOutputMuted)(void* self);
    // Returns whether an interruption of the system holds the output.
    bool (*isInterrupted)(void* self);
    // Opens the output again, such as after the system reset its audio services, while the voices go on.
    HaylenResult (*restartOutput)(void* self, HaylenError* error);
    // Opens a tap that hears every frame that the mix makes from then on, which is what the output plays, its mute included, or what the bus of the options plays, until that bus is removed.
    HaylenResult (*openTap)(void* self, const HaylenAudioMixerTapOptions* options, HaylenObject* result, HaylenError* error);
} HaylenAudioMixerTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioDecodersTable`.
static const char HAYLEN_AUDIO_DECODERS_SERVICE[] = "haylen.audio.Decoders";

// The decoders of sound files, which the `sound` asset type and every sound read their files through, starting with the decoders of the engine, of Ogg Vorbis, of Ogg Opus and of WAV, FLAC and MP3. A file whose first bytes a decoder of a plugin recognizes opens through it before the decoders of the engine.
typedef struct HaylenAudioDecodersTable {
    // Adds a decoder until its owner ends or it is removed.
    HaylenResult (*add)(void* self, HaylenObject decoder, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a decoder, while the streams that it opened stay with whoever holds them.
    HaylenResult (*remove)(void* self, HaylenHandle decoder, HaylenError* error);
    // Opens a file through the decoder that recognizes it, failing with `unsupported` when none does.
    HaylenResult (*open)(void* self, HaylenObject file, HaylenObject* result, HaylenError* error);
} HaylenAudioDecodersTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioEffectsTable`.
static const char HAYLEN_AUDIO_EFFECTS_SERVICE[] = "haylen.audio.Effects";

// The effects of the engine for plugins, such as a reverb, an echo or a filter, which a plugin makes by the name of their kind and hands the mixer as the objects that `Mixer.addEffect` and `Mixer.addBusEffect` take. Each effect is an object of a registered type, such as `FilterEffect` or `Reverb`, so `haylen.core.Types` reads and writes its properties by name and `haylen.tweens.Tweens` animates them while it plays.
typedef struct HaylenAudioEffectsTable {
    // Makes an effect of the engine by the name of its kind. It fails with `invalid` for a name that is no kind, an option that the kind does not take and a value out of the range of its option.
    HaylenResult (*create)(void* self, HaylenOwner owner, const HaylenAudioEffectsOptions* options, HaylenHandle* result, HaylenError* error);
    // Returns a handle of an effect of the engine that another part of the app put into the mixer, such as the limiter of the bus `master` that `Mixer.listBusEffects` writes. It fails with `unsupported` for an effect that a plugin wrote.
    HaylenResult (*fromObject)(void* self, HaylenObject effect, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Returns the effect as the object that the calls of the mixer take, such as `addBusEffect`, which then releases the object, and `removeBusEffect`, whose caller releases it. Every object of one effect names the same effect.
    HaylenResult (*share)(void* self, HaylenHandle effect, HaylenObject* result, HaylenError* error);
    // Returns the effect as an object of its registered type, whose properties are the options of its kind, what it measures, such as the `reduction` of a `Limiter`, and the `attached` and `tail` of every effect. The object is valid while the handle is.
    HaylenResult (*getInstance)(void* self, HaylenHandle effect, HaylenInstance* result, HaylenError* error);
    // Writes the level of each frequency bin of the newest spectrum of an effect of the kind `analyzer` into the view, from the lowest frequency, as many as fit, and returns how many it wrote. A level runs from 0 at the `minDecibels` of the effect to 1 at its `maxDecibels`. It fails with `unsupported` for an effect of another kind and with `invalid` for a view that holds no whole number of floats.
    HaylenResult (*readFrequencies)(void* self, HaylenHandle effect, varn_dataview* levels, uint64_t* result, HaylenError* error);
    // Writes the newest samples that an effect of the kind `analyzer` heard into the view, the oldest first and mixed down to one channel, as many as fit, and returns how many it wrote. It fails with `unsupported` for an effect of another kind and with `invalid` for a view that holds no whole number of floats.
    HaylenResult (*readWaveform)(void* self, HaylenHandle effect, varn_dataview* samples, uint64_t* result, HaylenError* error);
    // Lets the handle go, while the effect goes on in the voice or the bus that it processes.
    HaylenResult (*release)(void* self, HaylenHandle effect, HaylenError* error);
} HaylenAudioEffectsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioSoundsTable`.
static const char HAYLEN_AUDIO_SOUNDS_SERVICE[] = "haylen.audio.Sounds";

// The sounds of the engine for plugins, such as a sound file of the app or a file that a plugin downloaded, decoded or streamed, as the objects that `Mixer.play` and `Mixer.playMusic` take. A sound of a file of the app loads through `haylen.assets.Assets` as an asset of the type `sound`, whose value is an object of the registered type `Sound`.
typedef struct HaylenAudioSoundsTable {
    // Makes a sound of a file through the decoder that recognizes it, such as a file that a plugin holds in memory. A worker calls it for a sound that decodes whole, since a long one takes a while. It fails with `failed` for a file that no decoder recognizes or that does not decode.
    HaylenResult (*open)(void* self, HaylenObject file, const HaylenAudioSoundsOptions* options, HaylenObject* result, HaylenError* error);
    // Returns the sound of an object of the registered type `Sound`, such as the value that `Assets.getValue` answers for an asset of `sound`, as the object that the mixer takes. The sound stays after the asset goes. It fails with `invalid` for an object of another type.
    HaylenResult (*fromInstance)(void* self, HaylenInstance instance, HaylenObject* result, HaylenError* error);
    // Returns a sound of the engine as an object of the registered type `Sound`, which an asset type of a plugin hands out as the value of its assets, so the app loads them as sounds. The object is valid while the sound is. It fails with `unsupported` for a sound that a plugin wrote.
    HaylenResult (*getInstance)(void* self, HaylenObject sound, HaylenInstance* result, HaylenError* error);
} HaylenAudioSoundsTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioSessionTable`.
static const char HAYLEN_AUDIO_SESSION_SERVICE[] = "haylen.audio.Session";

// The audio session of the app, which combines the requests of its owners into the one session of the system that `haylen.platform.AudioSession` applies: the session of `haylen.json` while a voice that holds the session plays and the requests of scripts and plugins, such as a plugin whose player of the platform plays a video or a call. Recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield of the requests, so a plugin whose player holds the audio focus of the system lowers or pauses the mixer of the app instead of the mixer taking the focus back. While an interruption holds the sound, the request of the app stays as it was when it began.
typedef struct HaylenAudioSessionTable {
    // Adds a request until its owner ends or it is removed, which changes the session at once.
    HaylenResult (*addRequest)(void* self, const HaylenAudioSessionRequest* request, HaylenOwner owner, HaylenHandle* result, HaylenError* error);
    // Removes a request, which changes the session at once.
    HaylenResult (*removeRequest)(void* self, HaylenHandle request, HaylenError* error);
    // Returns the session that the requests combine into.
    void (*getState)(void* self, HaylenPlatformAudioSessionState* result);
    // Returns what the mixer of the app does under the requests.
    uint32_t (*getYield)(void* self);
    // Asks the system for the sound that an interruption took, for a person who asks the app to play, such as with the play of the controls of the system while another app keeps the sound. It answers once on the frame thread, during the call or later: `granted` once no interruption holds the sound, whose voices play on by then, and otherwise the answer of the system, `denied` with the sentence that says why, which leaves the interruption as it is. The engine never asks by itself. The end of the app drops the answer.
    HaylenResult (*endInterruption)(void* self, HaylenCallback answer, HaylenError* error);
} HaylenAudioSessionTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioOutputTable`.
static const char HAYLEN_AUDIO_OUTPUT_SERVICE[] = "haylen.audio.Output";

// The audio output that plays what the mixer of an app mixes, whose playback reads the mix on the realtime thread of the output. A runtime provides it where the audio library of the engine knows no output of the system, such as the page of a browser, whose playback is an audio worklet, or the output of a port, and a plugin provides it to play the mix anywhere else, such as the output of a professional sound card or a file. Without it the mixer plays through the device of the system that the audio library of the engine opens, and the mixer of a port with neither keeps time without sound, as a device that nobody hears would play.
typedef struct HaylenAudioOutputTable {
    // Opens a playback of the output that reads the mix until it is released. The mixer opens it on a thread of its own, or on the frame thread where the platform has no other thread, and goes on without sound while the system takes its time, so the call may block until the system answers.
    HaylenResult (*open)(void* self, const HaylenAudioOutputRequest* request, HaylenObject mix, HaylenObject* result, HaylenError* error);
    // Returns the channels that a playback opened now for a request of 0 channels would play, which follow the speakers of the route of the output, such as the speakers of the page that a browser reports. The mixer reads them before it opens a playback and once per frame on the frame thread, and opens the output again once the mix would play other channels on them than on those it opened with.
    uint32_t (*getRouteChannels)(void* self);
    // Returns how many times the route of the output moved, such as to headphones that the person plugs in or to other speakers that the person picks, which the mixer reads once per frame on the frame thread and publishes as a route change of the output whenever the count grows, as the system outputs report theirs. The first speakers that the output learns, such as those that a page reads once its first output made its audio context, are no change, since the app heard no route before them.
    uint32_t (*getRouteChanges)(void* self);
} HaylenAudioOutputTable;

// The qualified name by which plugins provide and require the service whose table is `HaylenAudioInputTable`.
static const char HAYLEN_AUDIO_INPUT_SERVICE[] = "haylen.audio.Input";

// The audio input of the app, such as the microphone of the device, which a plugin of the microphone provides together with its permission, since the engine owns no permission. A recording writes into the sink of the engine from the thread that records, and the audio session of the app records while a recording is open, as a call when it processes the voice.
typedef struct HaylenAudioInputTable {
    // Opens a recording of the input that writes into the sink once it starts, until it is released. A plugin fails with `denied` while the person has not granted the permission of the microphone, which the app asks for through the API of the plugin first.
    HaylenResult (*open)(void* self, const HaylenAudioInputRequest* request, HaylenObject sink, HaylenObject* result, HaylenError* error);
} HaylenAudioInputTable;

#ifdef __cplusplus
}
#endif
