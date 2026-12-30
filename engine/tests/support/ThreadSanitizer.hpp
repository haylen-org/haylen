#pragma once

namespace haylen::test {

// What the runtime of ThreadSanitizer leaves out of its reports in the programs of the tests.
class ThreadSanitizer final {
  public:
    ThreadSanitizer() = delete;

    // ThreadSanitizer sees only the synchronization of the code it instruments, while GLib and GIO come built from the system and lock with futexes of their own, so each buffer that two threads of GLib hand each other through such a lock reads as a race. The runtime leaves out the calls that these two libraries make themselves, and nothing that the engine or a dependency of the build does.
    // GStreamer and the FFmpeg behind its decoders come from the system too, and their threads hand each other buffers through the same locks and through counts of references. The runtime leaves out the races on memory that these libraries free or write themselves and the orders of the locks that GStreamer alone holds. The callbacks of the engine run below `libgstapp-1.0.so` and `libgobject-2.0.so`, which no rule names, so a race of the engine on its own memory still fails the tests.
    static constexpr const char* kSuppressions = "called_from_lib:libglib-2.0.so\n"
                                                 "called_from_lib:libgio-2.0.so\n"
                                                 "race:/gstreamer-1.0/\n"
                                                 "race:libgstreamer-1.0.so\n"
                                                 "race:libgstbase-1.0.so\n"
                                                 "race:libgstvideo-1.0.so\n"
                                                 "race:libgstaudio-1.0.so\n"
                                                 "race:libgsttag-1.0.so\n"
                                                 "race:libavcodec.so\n"
                                                 "race:libavutil.so\n"
                                                 "deadlock:/gstreamer-1.0/\n"
                                                 "deadlock:libgstreamer-1.0.so\n";
};

} // namespace haylen::test
