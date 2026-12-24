#pragma once

#include <utility>
#include <vector>

namespace haylen::core {

// Hands the values of a list that a provider of the contract keeps between its calls to a sink. The sink may call the provider again, which fills the list anew, so the list stands apart while its values cross and comes back with its room after the last one.
class SinkList final {
  public:
    template <typename Value, typename Write> static void write(std::vector<Value>& list, Write&& writeValue) {
        std::vector<Value> values = std::exchange(list, {});
        for (const Value& value : values) {
            writeValue(value);
        }

        list = std::move(values);
    }
};

} // namespace haylen::core
