#include "ui/ResultPage.hpp"

#include <format>
#include <vector>

#include "app/Sounds.hpp"
#include "ui/Nodes.hpp"

namespace marble {

using haylen::core::Json;

Json ResultPage::makeTree() {
    const Json title = Nodes::label(Nodes::text("result.title"), "title");
    const Json subtitle = Nodes::label(isFastest ? Nodes::text("result.fastest") : Nodes::text("result.done"), "body", "warningText");
    const Json reached = makeGoal(1, Nodes::text("result.reached"), Nodes::formatTime(run.getTime()));
    const Json coins = makeGoal(2, Nodes::text("result.coins"), std::format("{}/{}", run.getCoins(), run.getCoinTotal()));
    const Json fast = makeGoal(3, Nodes::text("result.fast"), Nodes::formatTime(run.getPar()));

    std::vector<Json> rows{title, subtitle, reached, coins, fast};
    if (hasNext) {
        rows.push_back(Nodes::with(Nodes::button("next", "result.next", "primary"), {{"autofocus", true}}));
    }
    rows.push_back(Nodes::with(Nodes::button("restart", "result.again", hasNext ? "default" : "primary"), {{"autofocus", !hasNext}}));
    rows.push_back(Nodes::button("leave", "result.leave"));
    return Nodes::card(470, 12, std::move(rows));
}

Json ResultPage::makeGoal(int number, const Json& text, const std::string& value) {
    const Json star = Nodes::with(Nodes::icon("star-empty", 58), {{"id", std::format("goal{}", number)}});
    const Json words = Nodes::with(Nodes::label(text, "body"), {{"grow", 1}, {"textAlign", "start"}});
    return Nodes::with(Nodes::row(14, {star, words, Nodes::label(value, "heading")}), {{"align", "stretch"}});
}

bool ResultPage::isEarned(int number) const noexcept {
    return number == 1 || (number == 2 && run.hasEveryCoin()) || (number == 3 && run.isFast());
}

void ResultPage::update(haylen::core::Engine& owner, float seconds) {
    time += seconds;
    if (shown == 3 || time < kPace * static_cast<float>(shown + 1)) {
        return;
    }

    ++shown;
    if (isEarned(shown)) {
        getGui()->set(std::format("goal{}", shown), {{"image", "ui/icons/star.webp"}});
        owner.getService<Sounds>().play(Sounds::Cue::Star, 1.0F, 1.0F + 0.12F * static_cast<float>(shown - 1));
    }
}

} // namespace marble
