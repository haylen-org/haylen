#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/graphics/VideoFile.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics::Video> {
    static constexpr const char* kName = "haylen.Video";
    using Storage = std::shared_ptr<haylen::graphics::Video>;
};

template <> struct Type<haylen::graphics::VideoFile> {
    static constexpr const char* kName = "haylen.VideoFile";
    using Storage = std::shared_ptr<haylen::graphics::VideoFile>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Installs `haylen.video`, which plays video files of the package into textures, the `Video` class and the `VideoFile` class of the asset `video`.
class VideoBinding final {
  public:
    // What `video:on` listens to.
    enum class Event : std::uint8_t {
        Ready,
        Complete,
        Error,
    };

    static void install(lua_State* L);

    // Pushes the file of the asset `video`.
    static void pushFile(lua_State* L, const std::shared_ptr<haylen::graphics::VideoFile>& file);

  private:
    // Releases the video when its owner ends.
    class Release final : public haylen::core::Connection::Link {
      public:
        Release(lua_State* state, std::weak_ptr<haylen::graphics::Video> target) : main(state), video(std::move(target)) {}
        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return !video.expired();
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }

      private:
        lua_State* main;
        std::weak_ptr<haylen::graphics::Video> video;
    };

    static constexpr std::array<std::string_view, 9> kLoadOptions{"bus", "volume", "muted", "loop", "rate", "autoplay", "processMode", "target", "owner"};
    static constexpr std::array<std::string_view, 1> kListenerOptions{"owner"};

    // Makes the video of the file or the path at index 1 with the options at index 2, which may also hold the keys of `extraFields`, such as the `cancel` of a load in the background. A path loads its asset at once, or in the background with `background`, which downloads a file that is not on the device first.
    [[nodiscard]] static std::shared_ptr<haylen::graphics::Video> create(lua_State* L, bool background, std::span<const std::string_view> extraFields, int& owner);

    static int load(lua_State* L);
    static int loadAsync(lua_State* L);
    static int play(lua_State* L);
    static int pause(lua_State* L);
    static int seek(lua_State* L);
    static int follow(lua_State* L);
    static int release(lua_State* L);
    static int on(lua_State* L);
    static int getTexture(lua_State* L);
    static int getFile(lua_State* L);
    static int getPath(lua_State* L);
    static int getWidth(lua_State* L);
    static int getHeight(lua_State* L);
    static int getDuration(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int isPlaying(lua_State* L);
    static int isSeeking(lua_State* L);
    static int isCompleted(lua_State* L);
    static int getState(lua_State* L);
    static int getError(lua_State* L);
    static int getFrameCount(lua_State* L);
    static int isLooping(lua_State* L);
    static int setLoop(lua_State* L);
    static int getRate(lua_State* L);
    static int setRate(lua_State* L);
    static int getVolume(lua_State* L);
    static int setVolume(lua_State* L);
    static int isMuted(lua_State* L);
    static int setMuted(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::lua::graphics::VideoBinding::Event> : EnumTable<haylen::lua::graphics::VideoBinding::Event> {
    static constexpr std::array<Entry, 3> kNames{{{"ready", Value::Ready}, {"complete", Value::Complete}, {"error", Value::Error}}};
};

} // namespace haylen::core
