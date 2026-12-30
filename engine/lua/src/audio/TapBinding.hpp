#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/audio/TapClient.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::audio {

// Installs `audio.openTap` and the `AudioTap` class, which hands the app the mix, or the sound of one bus, in the batches that arrived since its last read.
class TapBinding final {
  public:
    // A tap that the mixer of the contract opened, which the script holds until it closes it, its owner ends or the tap is collected.
    class AudioTap final {
      public:
        AudioTap(haylen::audio::TapClient tap, haylen::audio::TapClient::Format value) noexcept : client(tap), format(value) {}
        ~AudioTap();

        AudioTap(const AudioTap&) = delete;
        AudioTap& operator=(const AudioTap&) = delete;

        [[nodiscard]] bool isOpen() const noexcept;
        [[nodiscard]] const haylen::audio::TapClient::Format& getFormat() const noexcept {
            return format;
        }

        // Returns the client of the tap, or null once the script closed it.
        [[nodiscard]] const haylen::audio::TapClient* findClient() const noexcept;

        // Lets go of the tap, which the mixer feeds no more.
        void close() noexcept;

      private:
        haylen::audio::TapClient client;
        haylen::audio::TapClient::Format format;
    };

    static constexpr float kDefaultSeconds = 1.0F;

    // The most seconds of mix that a tap of Lua holds between two reads.
    static constexpr float kMaxSeconds = 60.0F;

    static void install(lua_State* L);

    // Opens a tap with `openTap({seconds, bus, owner})`, which hears the mix or the bus, holds `seconds` of it between two reads and closes when its owner ends.
    static int openTap(lua_State* L);

  private:
    // Closes the tap when its owner ends.
    class OwnerLink final : public haylen::core::Connection::Link {
      public:
        explicit OwnerLink(std::weak_ptr<AudioTap> value) noexcept : tap(std::move(value)) {}

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

      private:
        std::weak_ptr<AudioTap> tap;
        bool blocked = false;
    };

    static constexpr std::array<std::string_view, 3> kTapFields{"seconds", "bus", "owner"};

    static int read(lua_State* L);
    static int close(lua_State* L);
    static int getAvailable(lua_State* L);
    static int getDropped(lua_State* L);
    static int getSampleRate(lua_State* L);
    static int getChannels(lua_State* L);
    static int isClosed(lua_State* L);
};

} // namespace haylen::lua::audio

namespace haylen::lua {

template <> struct Type<haylen::lua::audio::TapBinding::AudioTap> {
    static constexpr const char* kName = "haylen.AudioTap";
    using Storage = std::shared_ptr<haylen::lua::audio::TapBinding::AudioTap>;
};

} // namespace haylen::lua
