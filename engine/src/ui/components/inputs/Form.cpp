#include "ui/components/inputs/Form.hpp"

#include <cstdint>

#include <imgui.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

// The fields that draw inside the form belong to it, so the platform hears them as one form, and a field of the form that submits in this frame sends the form.
void Form::render(Context& context, const math::Rect2D& bounds) {
    TextSession& session = context.getBackend().getTextSession();
    const ItemStack::Id id = context.getId("##form");
    const std::uint64_t outer = session.enterForm(id);
    Linear::render(context, bounds);
    session.leaveForm(outer);

    if (session.isSubmitted(id)) {
        context.emit(*this, Submitted{});
    }
}

} // namespace haylen::ui
