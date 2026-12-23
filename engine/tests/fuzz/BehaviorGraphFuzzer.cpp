#include <cstddef>
#include <cstdint>

#include "haylen/core/Json.hpp"
#include "support/BehaviorGraphRun.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as the JSON of one behavior graph of a glTF file, compiles and plays on a small model. A graph may fail only with the sentence that says which rule it breaks, and a text only as one that is no JSON.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const haylen::core::Json graph = haylen::core::Json::parse(data, data + size, nullptr, false);
    if (!graph.is_discarded()) {
        static_cast<void>(haylen::test::BehaviorGraphRun::play(graph));
    }

    return 0;
}
