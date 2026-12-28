#include "ui/CoursesPage.hpp"

#include <array>
#include <format>
#include <utility>

#include "app/Progress.hpp"
#include "course/CourseList.hpp"
#include "ui/Nodes.hpp"

namespace marble {

using haylen::core::Json;

Json CoursesPage::makeTree() {
    const Json stars = Nodes::with(Nodes::row(6, {Nodes::with(Nodes::icon("star-empty", 64), {{"id", "star1"}}), Nodes::with(Nodes::icon("star-empty", 64), {{"id", "star2"}}), Nodes::with(Nodes::icon("star-empty", 64), {{"id", "star3"}})}), {{"align", "center"}});
    const Json name = Nodes::with(Nodes::label("", "title"), {{"id", "name"}});
    const Json best = Nodes::with(Nodes::label("", "body", "textMuted"), {{"id", "best"}});
    const Json play = Nodes::with(Nodes::button("play", "courses.play", "primary"), {{"autofocus", true}, {"grow", 1}, {"iconColor", false}});
    const Json bar = Nodes::with(Nodes::row(12, {Nodes::iconButton("previous", "previous", "courses.previous"), play, Nodes::iconButton("next", "next", "courses.next")}), {{"align", "stretch"}});

    const Json panel{{"kind", "panel"}, {"maxWidth", 560}, {"align", "stretch"}, {"gap", 10}, {"children", {name, stars, best, bar}}};
    const Json spacer{{"kind", "spacer"}, {"grow", 1}};
    const Json top = Nodes::with(Nodes::iconButton("back", "back", "courses.back"), {{"align", "start"}});
    return Nodes::with(Nodes::column(12, {top, spacer, panel}), {{"padding", 24}, {"align", "stretch"}});
}

void CoursesPage::appear(haylen::core::Engine&) {
    show();
}

bool CoursesPage::press(std::string_view id) {
    if (id != "previous" && id != "next") {
        return false;
    }

    const std::size_t step = id == "next" ? 1 : CourseList::size() - 1;
    selected = (selected + step) % CourseList::size();
    show();
    turned.emit(selected);
    return true;
}

// A course opens once the one before it was finished.
bool CoursesPage::isOpen() const {
    return selected == 0 || getEngine().getService<Progress>().getBest(CourseList::kNames[selected - 1]).finished;
}

void CoursesPage::show() {
    const std::string_view course = CourseList::kNames[selected];
    const Progress::Best best = getEngine().getService<Progress>().getBest(course);
    haylen::ui::Gui& gui = *getGui();
    gui.set("name", {{"text", Nodes::text(std::format("course.{}", course))}});

    const std::array<bool, 3> stars{best.finished, best.everyCoin, best.fast};
    for (std::size_t index = 0; index < stars.size(); ++index) {
        gui.set(std::format("star{}", index + 1), {{"image", stars[index] ? "ui/icons/star.webp" : "ui/icons/star-empty.webp"}});
    }

    const Json line = !isOpen() ? Nodes::text("courses.locked") : best.time ? Nodes::text("courses.best", {{"time", Nodes::formatTime(*best.time)}}) : Nodes::text("courses.new");
    gui.set("best", {{"text", line}});
    gui.set("play", {{"enabled", isOpen()}, {"icon", isOpen() ? "" : "ui/icons/lock.webp"}});
}

} // namespace marble
