#include "ui/components/inputs/TextField.hpp"

#include "haylen/ui/Context.hpp"

namespace haylen::ui {

void TextField::describe(KindBuilder<TextField>& builder) {
    builder.name("TextField").parts({"surface", "text", "placeholder"}).event<TextEntry::Changed>().event<TextEntry::Submitted>();
    describeTextEntry(builder);
    builder.choiceOf<kKeyboards, &TextField::keyboard>("keyboard", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

void TextField::render(Context& context, const math::Rect2D&) {
    drawEntry(context);
}

} // namespace haylen::ui
