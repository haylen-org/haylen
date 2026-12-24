#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Effect.hpp"

namespace haylen::text {

// The names rich text markup refers to across an app: the effects that tags such as `[wave]` run, with the built-in effects registered from the start, and the icons of `[icon=name]`, such as input prompts.
class RichTextRegistry final {
  public:
    // An image region shown inline by `[icon=name]`. An icon without a size is as tall as the text and keeps the shape of its region.
    struct Icon {
        graphics::Texture texture;
        math::Rect2D source{};
        math::Vec2 size{};
    };

    RichTextRegistry();

    // Adds an effect under a tag name, replacing an effect the app registered before, until the connection that it returns ends. Markup tags and built-in effects keep their names. Rich text whose markup took the effect keeps it, and from the next frame it builds runs nothing for it while its connection is blocked or once its owner ended. An effect whose owner ended reads as absent and leaves the next time an effect registers.
    core::Connection addEffect(std::string name, Effect::Function effect, core::Lifetime owner = {});
    [[nodiscard]] const Effect::Function* findEffect(std::string_view name) const noexcept;
    [[nodiscard]] std::vector<std::string> getEffectNames() const;

    // Adds an icon under a name until its owner ends or the connection that it returns ends. The icon added last under a name answers, and the one before it answers again once that one leaves. Text that showed an icon that left lays out again.
    core::Connection addIcon(std::string name, Icon icon, core::Lifetime owner = {});
    [[nodiscard]] const Icon* findIcon(std::string_view name) const noexcept;

    // Grows whenever a name starts or stops answering with an icon, so the text that shows icons lays out again.
    [[nodiscard]] std::uint64_t getIconRevision();

    // Forgets the effects and icons the app registered and keeps the built-in effects, which the engine does before the Lua state closes.
    void clear();

  private:
    static constexpr std::array<std::string_view, 6> kBuiltInEffects{"wave", "shake", "tornado", "fade", "rainbow", "pulse"};

    // An effect that the app registered and the link of its connection, which ends once the effect is removed or replaced.
    struct EffectEntry final : core::Connection::Link {
        RichTextRegistry* registry = nullptr;
        std::string name;
        Effect::Function effect;
        core::Lifetime owner;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return registry != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // An icon that answers its name while its owner lives and its connection is neither disconnected nor blocked, and every change of that counts a revision of the icons.
    struct IconEntry final : core::Connection::Link {
        RichTextRegistry* registry = nullptr;
        std::string name;
        Icon icon;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override;
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    void addBuiltInEffects();

    // Lets the icons that were disconnected or whose owners ended go, which counts a revision for each owner that ended.
    void removeEndedIcons();

    // Whether the effect of the name was registered by an owner that ended.
    [[nodiscard]] bool isEnded(std::string_view name) const noexcept;

    std::map<std::string, Effect::Function, std::less<>> effects;
    std::map<std::string, std::shared_ptr<EffectEntry>, std::less<>> registrations;
    std::vector<std::shared_ptr<IconEntry>> icons;
    std::uint64_t iconRevision = 0;
};

} // namespace haylen::text
