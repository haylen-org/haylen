#include "support/ThreadSanitizer.hpp"

// The runtime of ThreadSanitizer calls the definition of the program before `main`, and `TSAN_OPTIONS` adds to it.
extern "C" const char* __tsan_default_suppressions();

extern "C" const char* __tsan_default_suppressions() {
    return haylen::test::ThreadSanitizer::kSuppressions;
}
