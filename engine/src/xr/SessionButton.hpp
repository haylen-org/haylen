#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "ui/components/buttons/ButtonBase.hpp"

namespace haylen::xr {

// The button that takes the person into XR and out of it. It asks the runtimes whether they run its mode, and says so and turns itself off where none does. A press asks for the session at once, inside the gesture of the person that a browser wants, and while a session of its mode is open, a press closes it. The session belongs to the app and not to the button, so it goes on once the GUI of the button leaves. The XR plugin adds the kind `xrButton` to the UI with it.
class SessionButton final : public ui::ButtonBase {
  public:
    static constexpr std::string_view kKind = "xrButton";

    // A session of the mode of the button opened or ended, whoever asked for it, and a request that the button made was refused.
    struct Entered {
        static constexpr std::string_view kName = "enter";

        static void describe(core::TypeBuilder<Entered>& type) {
            type.name("XrButtonEntered").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Exited {
        static constexpr std::string_view kName = "exit";

        static void describe(core::TypeBuilder<Exited>& type) {
            type.name("XrButtonExited").category(core::TypeDescriptor::Category::Event);
        }
    };
    struct Failed {
        static constexpr std::string_view kName = "fail";

        Xr::Refusal code = Xr::Refusal::Failed;
        std::string message;

        static void describe(core::TypeBuilder<Failed>& type) {
            type.name("XrButtonFailed").category(core::TypeDescriptor::Category::Event).field<&Failed::code>("code").field<&Failed::message>("message");
        }
    };

    explicit SessionButton(Xr& service) : xr(service) {}

    static void describe(ui::KindBuilder<SessionButton>& builder);

  protected:
    void render(ui::Context& context, const math::Rect2D& bounds) override;
    void drawingStopped(ui::Context& context) override;
    void completeProperties(const ui::PropertyReader& reader) override;
    [[nodiscard]] const ui::TextValue& getLabel() const noexcept override;
    [[nodiscard]] bool isAvailable() const noexcept override;

  private:
    // The modes of the button, since an inline session takes the person nowhere.
    static constexpr std::array<Session::Mode, 2> kModes{Session::Mode::ImmersiveVr, Session::Mode::ImmersiveAr};

    // What the label says: how to enter, how to leave, or that the device runs no session of the mode.
    enum class Stage : std::uint8_t {
        Outside,
        Inside,
        Unsupported,
    };

    void readFeatures(ui::PropertyReader& reader, std::string_view name, ui::Invalidation what);
    [[nodiscard]] core::Json writeFeatures(std::string_view name) const;

    // Asks the runtimes for the mode, and drops the answer to an earlier question.
    void ask();
    void request();
    [[nodiscard]] std::shared_ptr<Session> findSession() const;
    [[nodiscard]] Stage findStage(const Session* session) const noexcept;

    Xr& xr;
    Session::Options options{.mode = Session::Mode::ImmersiveVr};
    ui::TextValue exitText;
    ui::TextValue unsupportedText;
    std::array<ui::TextValue, 3> defaultTexts;
    std::optional<core::LifetimeSource> question;
    core::LifetimeSource life;
    std::optional<platform::SystemAnswer::State> support;
    std::optional<Failed> failure;
    Stage stage = Stage::Outside;
    bool opening = false;
    bool drawn = false;
};

} // namespace haylen::xr
