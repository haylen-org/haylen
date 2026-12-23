#include "xr/SessionButton.hpp"

#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/ui/Context.hpp"

namespace haylen::xr {

void SessionButton::describe(ui::KindBuilder<SessionButton>& builder) {
    const ui::Invalidation measured = ui::Invalidation::kLayout | ui::Invalidation::kAccessibility;
    builder.name("XrButton").parts({"icon", "label"}).event<Entered>().event<Exited>().event<Failed>();
    describeButton(builder);
    builder.property<&SessionButton::exitText>("exitText", {.invalidation = measured});
    builder.property<&SessionButton::unsupportedText>("unsupportedText", {.invalidation = measured});
    builder.choiceOf<kModes, &SessionButton::options, &Session::Options::mode>("mode", {.invalidation = measured, .flags = {.inspect = true}});
    builder.choice<&SessionButton::options, &Session::Options::space>("space", {.invalidation = ui::Invalidation::kNone, .flags = {.inspect = true}});
    builder.custom<&SessionButton::readFeatures, &SessionButton::writeFeatures>("required", {.invalidation = ui::Invalidation::kNone});
    builder.custom<&SessionButton::readFeatures, &SessionButton::writeFeatures>("optional", {.invalidation = ui::Invalidation::kNone});
}

void SessionButton::readFeatures(ui::PropertyReader& reader, std::string_view name, ui::Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    std::vector<std::string> features;
    const bool strings = ui::PropertyReader::isList(*listed) && std::ranges::all_of(*listed, [](const core::Json& entry) { return entry.is_string(); });
    if (!strings) {
        reader.fail(name, "must be a list of features of XR such as \"handTracking\"");
    }

    for (const core::Json& entry : *listed) {
        features.push_back(entry.get<std::string>());
    }

    (name == "required" ? options.required : options.optional) = std::move(features);
}

core::Json SessionButton::writeFeatures(std::string_view name) const {
    return core::Json(name == "required" ? options.required : options.optional);
}

void SessionButton::completeProperties(const ui::PropertyReader& reader) {
    const bool augmented = options.mode == Session::Mode::ImmersiveAr;
    defaultTexts[static_cast<std::size_t>(Stage::Outside)].literal = augmented ? "Enter AR" : "Enter VR";
    defaultTexts[static_cast<std::size_t>(Stage::Inside)].literal = augmented ? "Exit AR" : "Exit VR";
    defaultTexts[static_cast<std::size_t>(Stage::Unsupported)].literal = augmented ? "AR is not available" : "VR is not available";
    if (reader.has("mode")) {
        support.reset();
        question.reset();
        drawn = false;
    }
}

// The answer changes the label, and it may arrive in the call.
void SessionButton::ask() {
    question.emplace();
    // clang-format off
    xr.getSupport(options.mode, question->getLifetime(), [this](const platform::SystemAnswer& answer) {
        support = answer.state;
    });
    // clang-format on
}

// The session belongs to nobody but the app, and an answer that comes once the button is gone reaches nobody, since the session tells the app of itself.
void SessionButton::request() {
    opening = true;
    // clang-format off
    xr.requestSession(options, {}, [this, alive = life.getLifetime()](Xr::Opening answer) {
        if (alive.isEnded()) {
            return;
        }

        opening = false;
        if (answer.refusal) {
            core::Log::warning("{}", answer.message);
            failure = Failed{.code = *answer.refusal, .message = std::move(answer.message)};
        }
    });
    // clang-format on
}

std::shared_ptr<Session> SessionButton::findSession() const {
    const std::span<const std::shared_ptr<Session>> sessions = xr.getSessions();
    const auto found = std::ranges::find_if(sessions, [](const std::shared_ptr<Session>& session) { return session->getMode() != Session::Mode::Inline && session->getState() != Session::State::Ended; });
    return found != sessions.end() ? *found : nullptr;
}

// A session counts once the system made it, and while the system still asks the person, the label says how to enter.
SessionButton::Stage SessionButton::findStage(const Session* session) const noexcept {
    if (session != nullptr && session->getMode() == options.mode && session->getState() != Session::State::Idle) {
        return Stage::Inside;
    }

    const bool refused = support == platform::SystemAnswer::State::Unsupported || support == platform::SystemAnswer::State::Denied;
    return refused ? Stage::Unsupported : Stage::Outside;
}

void SessionButton::render(ui::Context& context, const math::Rect2D&) {
    if (!question) {
        ask();
    }

    const std::shared_ptr<Session> session = findSession();
    const Stage found = findStage(session.get());
    const Stage before = std::exchange(stage, found);
    if (before != found) {
        invalidatePaint();
        invalidateLayout();
    }

    if (std::exchange(drawn, true) && (before == Stage::Inside) != (found == Stage::Inside)) {
        if (found == Stage::Inside) {
            context.emit(*this, Entered{});
        } else {
            context.emit(*this, Exited{});
        }
    }

    if (failure) {
        context.emit(*this, *std::exchange(failure, std::nullopt));
    }

    if (!pressButton(context)) {
        return;
    }

    if (session && found == Stage::Inside) {
        session->close();
    } else if (!session && !opening) {
        request();
    }
}

// A button that shows again asks again, since the person may have connected a headset meanwhile.
void SessionButton::drawingStopped(ui::Context& context) {
    ButtonBase::drawingStopped(context);
    question.reset();
    drawn = false;
}

const ui::TextValue& SessionButton::getLabel() const noexcept {
    const std::array<const ui::TextValue*, 3> given{&ButtonBase::getLabel(), &exitText, &unsupportedText};
    const auto index = static_cast<std::size_t>(stage);
    return given[index]->isEmpty() ? defaultTexts[index] : *given[index];
}

// The person sees one immersive world at a time, so a session of the other mode turns the button off too.
bool SessionButton::isAvailable() const noexcept {
    if (stage == Stage::Inside) {
        return true;
    }

    const std::shared_ptr<Session> session = findSession();
    return stage == Stage::Outside && (!session || session->getMode() == options.mode);
}

} // namespace haylen::xr
