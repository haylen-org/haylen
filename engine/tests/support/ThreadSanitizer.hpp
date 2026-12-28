#pragma once

namespace haylen::test {

// What the runtime of ThreadSanitizer leaves out of its reports in the programs of the tests.
class ThreadSanitizer final {
  public:
    ThreadSanitizer() = delete;

    // ThreadSanitizer sees only the synchronization of the code it instruments, while GLib and GIO come built from the system and lock with futexes of their own, so each buffer that two threads of GLib hand each other through such a lock reads as a race. The runtime leaves out the calls that these two libraries make themselves, and nothing that the engine or a dependency of the build does.
    static constexpr const char* kSuppressions = "called_from_lib:libglib-2.0.so\ncalled_from_lib:libgio-2.0.so\n";
};

} // namespace haylen::test
