#include "runtime/linux/Gstreamer.hpp"

#include <dlfcn.h>

#include <string>

#include "haylen/core/ContractError.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

const Gstreamer::Library& Gstreamer::open() {
    const std::scoped_lock guard(lock);
    if (!loaded) {
        library = load();
        loaded = true;
    }

    if (!library) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "Videos play on Linux through GStreamer, which this system lacks. " + std::string(kInstall));
    }

    return *library;
}

// GStreamer brings GObject and GLib as its dependencies, whose functions the decoders find through its handle, and starts without the arguments of the process.
std::optional<Gstreamer::Library> Gstreamer::load() {
    void* core = dlopen("libgstreamer-1.0.so.0", RTLD_NOW | RTLD_LOCAL);
    if (core == nullptr) {
        return std::nullopt;
    }

    void* app = dlopen("libgstapp-1.0.so.0", RTLD_NOW | RTLD_LOCAL);
    Library loading;
    int (*initCheck)(int* count, char*** arguments, Error** error) = nullptr;
    if (app == nullptr || !findCore(core, loading) || !findApp(app, loading) || !Glib::find(core, initCheck, "gst_init_check")) {
        if (app != nullptr) {
            dlclose(app);
        }

        dlclose(core);
        return std::nullopt;
    }

    loading.handle = core;

    // A GStreamer that fails to start stays loaded, since it may have started threads of its own.
    Error* error = nullptr;
    if (initCheck(nullptr, nullptr, &error) == 0) {
        if (error != nullptr) {
            loading.freeError(error);
        }

        return std::nullopt;
    }

    return loading;
}

bool Gstreamer::findCore(void* core, Library& loading) {
    bool complete = true;
    complete = Glib::find(core, loading.makeElement, "gst_element_factory_make") && complete;
    complete = Glib::find(core, loading.newPipeline, "gst_pipeline_new") && complete;
    complete = Glib::find(core, loading.addToBin, "gst_bin_add") && complete;
    complete = Glib::find(core, loading.linkElements, "gst_element_link") && complete;
    complete = Glib::find(core, loading.getStaticPad, "gst_element_get_static_pad") && complete;
    complete = Glib::find(core, loading.linkPads, "gst_pad_link") && complete;
    complete = Glib::find(core, loading.isPadLinked, "gst_pad_is_linked") && complete;
    complete = Glib::find(core, loading.getCurrentCaps, "gst_pad_get_current_caps") && complete;
    complete = Glib::find(core, loading.getStickyEvent, "gst_pad_get_sticky_event") && complete;
    complete = Glib::find(core, loading.parseTags, "gst_event_parse_tag") && complete;
    complete = Glib::find(core, loading.peekTag, "gst_tag_list_peek_string_index") && complete;
    complete = Glib::find(core, loading.capsFromString, "gst_caps_from_string") && complete;
    complete = Glib::find(core, loading.getStructure, "gst_caps_get_structure") && complete;
    complete = Glib::find(core, loading.getStructureName, "gst_structure_get_name") && complete;
    complete = Glib::find(core, loading.getStructureInt, "gst_structure_get_int") && complete;
    complete = Glib::find(core, loading.unrefMiniObject, "gst_mini_object_unref") && complete;
    complete = Glib::find(core, loading.unrefObject, "gst_object_unref") && complete;
    complete = Glib::find(core, loading.sinkObject, "gst_object_ref_sink") && complete;
    complete = Glib::find(core, loading.setState, "gst_element_set_state") && complete;
    complete = Glib::find(core, loading.syncStateWithParent, "gst_element_sync_state_with_parent") && complete;
    complete = Glib::find(core, loading.getBus, "gst_element_get_bus") && complete;
    complete = Glib::find(core, loading.popMessage, "gst_bus_timed_pop_filtered") && complete;
    complete = Glib::find(core, loading.parseError, "gst_message_parse_error") && complete;
    complete = Glib::find(core, loading.queryDuration, "gst_element_query_duration") && complete;
    complete = Glib::find(core, loading.seekSimple, "gst_element_seek_simple") && complete;
    complete = Glib::find(core, loading.getSampleBuffer, "gst_sample_get_buffer") && complete;
    complete = Glib::find(core, loading.getSampleCaps, "gst_sample_get_caps") && complete;
    complete = Glib::find(core, loading.getBufferSize, "gst_buffer_get_size") && complete;
    complete = Glib::find(core, loading.extractBuffer, "gst_buffer_extract") && complete;
    complete = Glib::find(core, loading.newBuffer, "gst_buffer_new_allocate") && complete;
    complete = Glib::find(core, loading.fillBuffer, "gst_buffer_fill") && complete;
    complete = Glib::find(core, loading.coreErrorQuark, "gst_core_error_quark") && complete;
    complete = Glib::find(core, loading.streamErrorQuark, "gst_stream_error_quark") && complete;
    complete = Glib::find(core, loading.freeError, "g_error_free") && complete;
    complete = Glib::find(core, loading.freeMemory, "g_free") && complete;
    return complete;
}

// The library of app elements brings the base library of GStreamer, whose sinks decide whether they wait for the clock.
bool Gstreamer::findApp(void* app, Library& loading) {
    bool complete = true;
    complete = Glib::find(app, loading.setSourceCallbacks, "gst_app_src_set_callbacks") && complete;
    complete = Glib::find(app, loading.setSourceStreamType, "gst_app_src_set_stream_type") && complete;
    complete = Glib::find(app, loading.setSourceSize, "gst_app_src_set_size") && complete;
    complete = Glib::find(app, loading.pushBuffer, "gst_app_src_push_buffer") && complete;
    complete = Glib::find(app, loading.endStream, "gst_app_src_end_of_stream") && complete;
    complete = Glib::find(app, loading.setSinkCaps, "gst_app_sink_set_caps") && complete;
    complete = Glib::find(app, loading.setSinkMaxBuffers, "gst_app_sink_set_max_buffers") && complete;
    complete = Glib::find(app, loading.setSinkSync, "gst_base_sink_set_sync") && complete;
    complete = Glib::find(app, loading.pullSample, "gst_app_sink_try_pull_sample") && complete;
    complete = Glib::find(app, loading.pullPreroll, "gst_app_sink_try_pull_preroll") && complete;
    complete = Glib::find(app, loading.isSinkAtEnd, "gst_app_sink_is_eos") && complete;
    return complete;
}

} // namespace haylen::platform::linux
