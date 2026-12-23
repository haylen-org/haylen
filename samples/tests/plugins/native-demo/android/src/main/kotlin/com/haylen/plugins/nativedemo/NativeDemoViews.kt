package com.haylen.plugins.nativedemo

import dev.haylen.plugin.HaylenPluginContext

// The native views of the demo that the `nativeView` nodes of the GUIs show, `video`, the moving island, `page`, a page of the plugin in a web view, and `rows`, a list that the system scrolls, which both show only in the `layered` mode.
object NativeDemoViews {
    fun add(context: HaylenPluginContext) {
        context.views().add("video") { request -> NativeDemoIslandView.make(request, context) }
        context.views().add("page") { request -> NativeDemoPageView.make(request) }
        context.views().add("rows") { request -> NativeDemoRowsView.make(request) }
    }
}
