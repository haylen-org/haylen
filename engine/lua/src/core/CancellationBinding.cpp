#include "core/CancellationBinding.hpp"

#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::core {

int CancellationBinding::newCancellation(lua_State* L) {
    lua::Userdata::emplace<lua::Cancellation>(L, std::make_shared<lua::Cancellation>());
    return 1;
}

// Gives up every call that took the cancellation and has not finished, and every call that takes it later.
int CancellationBinding::cancel(lua_State* L) {
    lua::Userdata::checkShared<lua::Cancellation>(L, 1)->cancel();
    return 0;
}

int CancellationBinding::isCancelled(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::checkShared<lua::Cancellation>(L, 1)->isCancelled());
    return 1;
}

void CancellationBinding::install(lua_State* L) {
    lua::ClassBuilder<lua::Cancellation>(L).function("cancel", &lua::Binding::native<&cancel>).property("cancelled", &lua::Binding::native<&isCancelled>).install();
}

} // namespace haylen::lua::core
