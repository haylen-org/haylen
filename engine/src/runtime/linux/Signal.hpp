#pragma once

namespace haylen::platform::linux {

// A signal of a GObject that an observer hears, such as a change of a monitor of GIO or a stream that a decoder of GStreamer finds, connected with the observer as the data of its callback until the observer disconnects it. A signal of GIO arrives while the main context of GLib runs, once per frame on the frame thread, and a signal of GStreamer on the thread of the pipeline that emits it.
class Signal final {
  public:
    using Callback = void (*)();

    // Whether the signal holds a reference to its object, which it lets go of when it disconnects, as for an object that a `dup` function of GIO returns.
    enum class Reference {
        Borrowed,
        Owned,
    };

    // Finds the functions of GObject in the library of GIO, whose dependencies bring it, and returns whether it has them.
    [[nodiscard]] bool load(void* library);

    // Connects the callback to the signal of the object.
    void connect(void* object, Reference reference, const char* name, Callback callback, void* data);

    // Disconnects the callback, and lets go of the object when the signal holds it.
    void disconnect();

  private:
    unsigned long (*connectData)(void* instance, const char* signal, Callback handler, void* data, void (*destroy)(void*, void*), int flags) = nullptr;
    void (*disconnectHandler)(void* instance, unsigned long handler) = nullptr;
    void (*unrefObject)(void* object) = nullptr;

    void* object = nullptr;
    Reference reference = Reference::Borrowed;
    unsigned long handler = 0;
};

} // namespace haylen::platform::linux
