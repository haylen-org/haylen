#include "haylen/ui/Message.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/SimilarName.hpp"
#include "haylen/ui/MessageStyles.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "ui/MessageContent.hpp"

namespace haylen::ui {

void Message::Content::read(PropertyReader& reader) {
    reader.read("title", Invalidation::kLayout | Invalidation::kAccessibility, title);
    reader.read("text", Invalidation::kLayout | Invalidation::kAccessibility, text);
    reader.read("action", Invalidation::kNone, action);
    reader.read("icon", Invalidation::kLayout | Invalidation::kAccessibility, icon);
    reader.readChoice<Widgets::Tone>("tone", Invalidation::kPaint, tone);
    reader.readChoice<Variant>("variant", Invalidation::kLayout, variant);
    reader.readChoice<Indicator>("indicator", Invalidation::kPaint, indicator);
    reader.read("progress", Invalidation::kPaint, progress, 0.0F, 1.0F);
    reader.read("closable", Invalidation::kLayout, closable);
    if (reader.has("duration")) {
        float seconds = 0.0F;
        reader.read("duration", Invalidation::kNone, seconds, 0.0F, 3600.0F);
        duration = seconds;
    }
}

// The style sets where a message stacks before its own properties do, such as a banner at the top under the status bar, and the message keeps what its style says from now on.
Message::Message(const core::Json& properties, MessageStyles& styles) : content(std::make_unique<Content>()) {
    checkKeys(properties, true);
    std::vector<std::string_view> used;
    PropertyReader reader(properties, "message", used);
    reader.read("style", Invalidation::kStyle, style);
    content->style = *styles.get(style).entry;

    core::Fnv1a<std::uint64_t> hash;
    hash.mix(style);
    styleKey = hash.getValue();

    reader.readChoice<Priority>("priority", Invalidation::kLayout, priority);
    content->position = content->style.position;
    reader.readChoice<MessageStack::Position>("position", Invalidation::kLayout, content->position);
    reader.readChoice<MessageStack::Arrangement>("arrangement", Invalidation::kLayout, content->arrangement);
    reader.read("expandable", Invalidation::kLayout, content->expandable);
    content->read(reader);
    reader.finish();
    checkText(*content);
}

Message::~Message() = default;

void Message::checkKeys(const core::Json& properties, bool creating) {
    if (!properties.is_object()) {
        throw std::invalid_argument("The properties of a message must be an object.");
    }

    for (const auto& [key, value] : properties.items()) {
        const bool described = std::ranges::find(kContentKeys, key) != kContentKeys.end();
        const bool placed = std::ranges::find(kPlacementKeys, key) != kPlacementKeys.end();
        if (!described && !placed) {
            core::SimilarName similar(key, kContentKeys);
            std::ranges::for_each(kPlacementKeys, [&similar](std::string_view name) { similar.offer(name); });
            throw std::invalid_argument("A message has no property \"" + key + "\"." + similar.getQuestion());
        }

        if (placed && !creating) {
            throw std::invalid_argument("The property \"" + key + "\" of a message is set when it shows, and an update cannot change it.");
        }
    }
}

void Message::checkText(const Content& checked) {
    if (checked.title.isEmpty() && checked.text.isEmpty()) {
        throw std::invalid_argument("A message needs a \"title\" or a \"text\".");
    }
}

void Message::update(const core::Json& properties) {
    checkKeys(properties, false);
    Content changed = *content;
    std::vector<std::string_view> used;
    PropertyReader reader(properties, "message", used);
    changed.read(reader);
    reader.finish();
    checkText(changed);

    *content = std::move(changed);
    if (properties.contains("duration")) {
        elapsed = 0.0F;
    }
}

void Message::dismiss() {
    leave(Reason::Dismissed);
}

void Message::leave(Reason why) {
    if (phase == Phase::Leaving || phase == Phase::Gone) {
        return;
    }

    reason = why;
    phase = phase == Phase::Waiting ? Phase::Gone : Phase::Leaving;
    fresh = true;
}

void Message::vanish() {
    if (phase == Phase::Gone) {
        return;
    }

    if (!reason) {
        reason = Reason::Owner;
    }

    phase = Phase::Gone;
}

float Message::getDuration() const noexcept {
    if (content->duration) {
        return *content->duration;
    }

    return content->action.isEmpty() ? content->style.duration : content->style.actionDuration;
}

} // namespace haylen::ui
