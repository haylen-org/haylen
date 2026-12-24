#include "haylen/core/HeldCallback.hpp"

#include <utility>

namespace haylen::core {

HeldCallback::HeldCallback(const Lifetime& owner, ContractCallback value) : callback(std::move(value)), ending(owner.onEnd([this] { end(); })) {}

void HeldCallback::invoke(const HaylenStruct& arguments) {
    class Call final {
      public:
        explicit Call(HeldCallback& value) noexcept : held(value) {
            ++held.calls;
        }

        ~Call() {
            --held.calls;
            if (held.calls == 0 && held.ended) {
                held.callback.release();
            }
        }

        Call(const Call&) = delete;
        Call& operator=(const Call&) = delete;

      private:
        HeldCallback& held;
    };

    const Call call(*this);
    callback.invoke(arguments);
}

void HeldCallback::end() noexcept {
    ended = true;
    if (calls == 0) {
        callback.release();
    }
}

} // namespace haylen::core
