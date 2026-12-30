#pragma once

#include <miniaudio.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "audio/BinauralPanner.hpp"
#include "audio/BufferSource.hpp"
#include "audio/BusTap.hpp"
#include "audio/Device.hpp"
#include "audio/EffectChain.hpp"
#include "audio/Fader.hpp"
#include "audio/ReaderSource.hpp"
#include "audio/SendSplitter.hpp"
#include "audio/SpeakerPanner.hpp"
#include "audio/StreamSource.hpp"
#include "audio/TapSet.hpp"
#include "audio/VoiceLevel.hpp"
#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/PanSpatializer.hpp"
#include "haylen/audio/Session.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::platform {
class AudioStream;
}

namespace haylen::audio {

// The miniaudio engine of a mixer with its device, buses and playing voices.
struct MixerState {
    struct Bus {
        Mixer::BusId id;
        std::string name;
        Bus* parent = nullptr;
        ma_sound_group group{};
        std::unique_ptr<EffectChain> effects;

        // The node that hands the sound of the bus to its taps, between its effects and the bus above it, which exists while a tap hears the bus.
        std::unique_ptr<BusTap> tap;

        // The volume and the mute as the mix hears them, which the effects of the bus own.
        Fader* fader = nullptr;
        core::ProcessMode processMode = core::ProcessMode::Inherit;
        Mixer::PanningModel panningModel = Mixer::PanningModel::Inherit;
        float volume = 1.0F;
        bool muted = false;
        Mixer::BusSession session = Mixer::BusSession::Hold;

        // The owner of the bus, whose end removes it, and the action that waits for that end.
        core::Lifetime owner;
        core::Connection ending;
    };

    // One playing sound or audio stream with its own data source, so every voice keeps an independent cursor over shared sound data, and a streamed sound decodes ahead of each of its voices on its own. A voice plays only while nothing holds it: its own pause, a pause of every voice for a reason, or its process mode during the engine pause.
    struct Voice {
        static constexpr std::uint8_t kVoiceHold = 1U << 0U;
        static constexpr std::uint8_t kAppHold = 1U << 1U;
        static constexpr std::uint8_t kInterruptionHold = 1U << 2U;
        static constexpr std::uint8_t kSessionHold = 1U << 3U;

        // A share of the voice that another bus plays too.
        struct Send {
            Bus* bus = nullptr;
            float level = 0.0F;
        };

        Mixer::VoiceId id = 0;
        Sound sound;
        std::shared_ptr<platform::AudioStream> stream;

        // The bus that the voice plays on, which is its home bus unless a zone routes it.
        Bus* bus = nullptr;
        Bus* home = nullptr;
        std::unique_ptr<BufferSource> bufferSource;
        std::unique_ptr<ReaderSource> readerSource;
        std::unique_ptr<StreamSource> streamSource;
        ma_sound handle{};
        bool handleReady = false;
        std::unique_ptr<EffectChain> effects;
        core::ProcessMode processMode = core::ProcessMode::Inherit;
        float volume = 1.0F;
        float pan = 0.0F;
        float lowFrequencySend = 0.0F;
        float pitch = 1.0F;
        std::uint8_t priority = Mixer::kDefaultPriority;
        std::optional<Emitter> emitter;
        math::Vec3 lastPosition{};
        math::Vec3 measuredVelocity{};
        Spatializer::Mix spatial{};
        Mixer::Occlusion occlusion{};

        // The sends that the app gave the voice and the send of the zone it plays in, which reach their buses through the splitter while the voice has any.
        std::vector<Send> sends;
        Send zoneSend{};
        std::unique_ptr<SendSplitter> splitter;

        // The volume, the balance and the fades as the mix hears them, which the effects of the voice own.
        VoiceLevel* level = nullptr;

        // The high shelf that muffles a positional voice, which the first spatial mix that lowers the highs places at the head of the effects of the voice, which own it.
        FilterEffect* highShelf = nullptr;

        // The speaker panner of a voice on a surround layout, which the effects of the voice own once it is positional, panned or sends to the low-frequency channel.
        SpeakerPanner* panner = nullptr;

        // The binaural panner of a voice on headphones, which the effects of the voice own once it played binaural, with whether the voice is one of the binaural voices or plays as a balance of the ears.
        BinauralPanner* binaural = nullptr;
        bool binauralSlot = false;
        Mixer::PanningModel panningModel = Mixer::PanningModel::Inherit;
        std::uint8_t holds = 0;
        bool processHeld = false;
        bool started = false;
        bool everStarted = false;
        bool stopped = false;
        bool music = false;

        // The frame of the engine clock where the fade of the stop ends.
        ma_uint64 silentAt = 0;

        // Whether the voice of a streamed sound plays silence while the bytes of its file have not arrived, as the last update found it.
        bool buffering = false;

        Voice() = default;
        ~Voice();

        Voice(const Voice&) = delete;
        Voice& operator=(const Voice&) = delete;

        // The data source that the voice reads, which keeps its cursor while the mix builds its graph again.
        [[nodiscard]] ma_data_source* getSource() const noexcept;

        [[nodiscard]] bool isHeld() const noexcept {
            return holds != 0 || processHeld;
        }
        void setHold(std::uint8_t hold, bool value) noexcept {
            holds = static_cast<std::uint8_t>(value ? holds | hold : holds & ~hold);
        }
    };

    // The limit of a sound with the app time of its last play. The sound stays a weak reference, so a limit never keeps the data of a sound alive.
    struct Limited {
        std::weak_ptr<const SoundData> sound;
        Mixer::Limit limit;
        std::optional<double> lastPlay;
    };

    // A zone of the app with its id, in the order the zones were added.
    struct ZoneEntry {
        Mixer::ZoneId id = 0;
        Mixer::Zone zone;
    };

    // The effects of a finished voice, which keep sounding into its bus until the end frame of the engine clock.
    struct Tail {
        std::unique_ptr<EffectChain> effects;
        ma_uint64 endFrame = 0;
    };

    static constexpr ma_uint64 kSilentBlockFrames = 1024;

    // How long a mix that nobody hears goes on after its last voice, longer than any room rings.
    static constexpr float kSettleSeconds = 10.0F;

    // How long the output goes on after the last sound that anyone heard, longer than any room rings too.
    static constexpr float kRestSeconds = kSettleSeconds;

    // The corner of the high shelf of a positional voice, the frequency that the gain of its highs refers to.
    static constexpr float kHighShelfCutoff = 5000.0F;

    // The distance from the center of the head within which a binaural voice comes no nearer to the ears.
    static constexpr float kNearestToHead = 2.0F * HrtfSet::kHeadRadius;

    MixerState(const Mixer::Setup& setup, core::JobSystem& jobSystem) : output(setup), jobs(jobSystem), layout(setup.layout.value_or(ChannelLayout::Kind::Stereo)) {}
    ~MixerState();

    MixerState(const MixerState&) = delete;
    MixerState& operator=(const MixerState&) = delete;

    [[nodiscard]] std::uint32_t toFrames(float seconds) const;
    [[nodiscard]] static std::uint8_t toHold(Mixer::PauseReason reason) noexcept;

    // The volume that the fader of a bus reaches, its own volume, lowered on the master bus while the mixer ducks under the player of a request of the audio session.
    [[nodiscard]] float getFaderVolume(const Bus& bus) const noexcept;

    // Tells whether the voices of a bus and of every bus above it hold the audio session.
    [[nodiscard]] static bool holdsSession(const Bus& bus) noexcept;

    // Starts the miniaudio engine in the layout, whose mono sounds play through the front pair alone.
    void startEngine(std::uint32_t sampleRate);

    // Builds the engine, the buses and the voices again in another layout while the output waits, keeping the cursors, settings and effects of every voice and bus, and closes the open taps, whose channels the mix no longer has.
    void relayout(const ChannelLayout& value);

    // Returns the bus of the id, or null for one that the mixer does not have, which `getBus` throws for.
    [[nodiscard]] Bus* findBus(Mixer::BusId id) const noexcept;
    [[nodiscard]] Bus& getBus(Mixer::BusId id) const;

    // Returns the bus of the name, the one added last while a hot reload holds two of them, or null when no bus has it.
    [[nodiscard]] Bus* findBus(std::string_view name) const noexcept;

    // Whether the bus plays through the other one, directly or through the buses between them.
    [[nodiscard]] static bool isUnder(const Bus& bus, const Bus& other) noexcept;
    [[nodiscard]] Voice* findVoice(Mixer::VoiceId id) const noexcept;

    // Adds a bus, which keeps the volume and the mute of the bus whose name it takes, if any.
    Bus& addBus(const std::string& name, Bus* parent, const Bus* previous = nullptr);

    // Removes a bus after everything that plays through it moved to its parent or to the bus that took its name.
    void removeBus(const Bus& bus);

    // Takes a voice off a bus that leaves, whose place the target takes, and gives its sends to the successor or drops them without one.
    void leaveBus(Voice& voice, const Bus& bus, Bus& target, Bus* successor);

    // Makes the group of the bus under its parent in the engine and chains its effects.
    void connect(Bus& bus);

    // Feeds what the bus plays into the bus above it, through the node of its taps while it has one.
    void feedParent(Bus& bus);

    // Places the node of the taps of the bus once one hears it, and takes it out once none does. The master bus needs none, since its taps hear the mix as it leaves for the output.
    void followTaps(Bus& bus);

    // Makes the sound of the voice in the engine from its source, on its bus, whose level opens from silence over the seconds.
    void connect(Voice& voice, float fadeInSeconds);

    // Creates a voice on the bus of the options with their volume, pan, pitch, emitter and process mode, which `start` gives a source.
    [[nodiscard]] std::unique_ptr<Voice> createVoice(const Mixer::PlayOptions& options);

    // Starts the voice with its source and the rest of the options and returns it, or returns null when the limit of its sound refuses it, which destroys the voice. Everything that can fail runs before the voice limit makes room, so a voice that fails to start never stops another one.
    Voice* start(std::unique_ptr<Voice> voice, const Mixer::PlayOptions& options);

    // Resolves the process mode of a voice through its bus and the buses above it, where `Inherit` at `master` means `Pausable`.
    [[nodiscard]] core::ProcessMode resolveMode(const Voice& voice) const noexcept;
    [[nodiscard]] core::ProcessMode resolveMode(const Bus& bus) const noexcept;

    // Resolves the panning model of a voice through its bus and the buses above it, where `Inherit` at `master` and `Auto` take `Hrtf` while headphones play the mix and `Speakers` otherwise.
    [[nodiscard]] Mixer::PanningModel resolvePanning(const Voice& voice) const noexcept;

    // Whether a voice plays from its place through the responses of the ears, which only a positional voice on a stereo layout does.
    [[nodiscard]] bool isBinaural(const Voice& voice) const noexcept;

    // Returns the responses that a new binaural voice plays, the set that the app gave or the head that the mixer generates the first time a voice needs it.
    [[nodiscard]] const std::shared_ptr<const HrtfSet>& getBinauralSet();

    // Starts or stops a voice to match what holds it.
    void refresh(Voice& voice);
    void refreshAll();

    // Applies the voice volume, pan, pitch and highs with what the spatializer last gave a positional voice, and its place among the speakers of a surround layout.
    void apply(Voice& voice);

    // Wires the end of the effects of the voice to its bus and to the buses of its sends, through a splitter while it sends anywhere, and sets the level of each send with the reverb share of its occlusion.
    void route(Voice& voice);

    // Sets the level of each send of a voice that already has its splitter.
    void applySends(Voice& voice) const;

    // Routes and sends every positional voice by the zone it plays in, if any.
    void applyZones();

    // Places a voice that has a binaural panner at the direction of its place with the gain that each ear hears from its distance, or as a balance of the ears when it is not one of the binaural voices.
    void placeBinaural(Voice& voice) const;

    // Asks the spatializer what the mix applies to a positional voice from its place relative to the listener.
    void place(Voice& voice) const;

    // Gives the voice the emitter, which starts at rest when the voice was not positional in its space before, and applies its place.
    void setEmitter(Voice& voice, const Emitter& value);

    // Places and applies every positional voice again, such as after the settings or the spatializer changed.
    void placeAll();

    // Moves the listener and what plays in the world to an origin moved by the offset, with the place from which each voice measures its velocity.
    void shiftOrigin(const math::DVec3& offset);

    [[nodiscard]] Spatialization& getSpatialization(Emitter::Space space) noexcept;
    [[nodiscard]] const Spatialization& getSpatialization(Emitter::Space space) const noexcept;

    // Posts the fill of a voice of a streamed sound to the I/O pool when its ring needs one.
    void fill(Voice& voice) const;

    // Hands the effects of a voice that is about to go over to the tails when they ring on.
    void retire(Voice& voice);

    [[nodiscard]] EffectChain& getEffects(Voice& voice);

    // Mixes and discards the frames of the elapsed seconds while the output runs without a device to play it, so voices, fades and effect tails move on in real time without sound. While none of them moves, only the time of the mix goes on.
    void advance(float deltaSeconds);

    // Whether any voice moves on now, which one that is paused, stopped or finished does not.
    [[nodiscard]] bool isPlaying() const noexcept;

    // Lets the output rest once the app played nothing and the person did nothing for `kRestSeconds`, unless a tap hears the mix, and keeps it awake otherwise.
    void followRest();

    // Starts an output that rests again, and keeps it awake for `kRestSeconds`.
    void wakeOutput();

    // Keeps the mix without a device going for the seconds of a fade and until the effects of the buses rang out.
    void stayAwake(float seconds) noexcept;

    // Releases the voices that finished and the tails that rang out, and a voice that ends while it buffers ends its buffering.
    void releaseFinished();

    // Notes the voices of streamed sounds that started or ended buffering since the last update.
    void followBuffering();

    // Measures the velocities of positional voices over the elapsed seconds, picks the loudest binaural voices and applies their place.
    void spatialize(float deltaSeconds);

    // Stops the voice over the fade, at least the declick ramp.
    void fadeOut(Voice& voice, float seconds);

    [[nodiscard]] Limited* findLimit(const Sound& sound);

    // Whether the limit of the sound lets a new voice play, which it refuses within its cooldown or when its voices are full and it steals none.
    [[nodiscard]] bool admits(const Limited& limited) const;

    // Stops voices of the limited sound until a new one fits, the oldest or the quietest first.
    void makeRoomFor(Limited& limited);

    // Stops voices that are not music, the lowest priority first, then the quietest and then the oldest, until a new one fits.
    void makeRoom();

    // The output stops reading the engine first thing in the destructor, before the voices, the buses and the engine go.
    Device output;
    core::JobSystem& jobs;
    TapSet taps;
    ma_engine engine{};
    bool engineReady = false;
    ChannelLayout layout;
    std::size_t maxVoices = 0;
    // The buses in the order they were added, where every bus comes after its parent.
    std::vector<std::unique_ptr<Bus>> buses;
    std::uint32_t nextBus = 0;
    std::vector<std::unique_ptr<Voice>> voices;
    std::vector<Tail> tails;
    std::unordered_map<const SoundData*, Limited> limits;
    std::vector<ZoneEntry> zones;
    Mixer::ZoneId nextZone = 1;
    double clock = 0.0;
    double restsAt = 0.0;

    // The clock from which an output that plays nothing may rest.
    double outputRestsAt = 0.0;
    Mixer::VoiceId nextVoice = 1;

    // Whether `play` starts nothing, while the snapshots play steps again.
    bool holdingPlays = false;
    Mixer::VoiceId musicVoice = 0;
    bool outputMuted = false;
    Session::Yield yield = Session::Yield::None;
    Listener listener{};
    std::array<Spatialization, 2> spatializations{Spatialization::getDefault(Emitter::Space::Plane), Spatialization::getDefault(Emitter::Space::World)};
    std::shared_ptr<Spatializer> spatializer = std::make_shared<PanSpatializer>();
    Mixer::Headphones headphones = Mixer::Headphones::Unknown;
    std::size_t maxBinauralVoices = 0;
    std::shared_ptr<const HrtfSet> hrtfSet;
    std::shared_ptr<const HrtfSet> generatedHrtfSet;

    // The voices that may play binaural in this update, which keeps its storage between updates.
    std::vector<Voice*> binauralCandidates;

    // The changes of buffering that this update publishes, which keeps its storage between updates.
    std::vector<Mixer::AudioBuffering> bufferingChanges;
    std::vector<Mixer::AudioPlaybackFailed> playbackFailures;
    math::Random random;
    bool processPaused = false;
    std::vector<float> silentBlock;
    double silentFrames = 0.0;
};

} // namespace haylen::audio
