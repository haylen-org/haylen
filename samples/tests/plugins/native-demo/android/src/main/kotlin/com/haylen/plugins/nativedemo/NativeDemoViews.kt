package com.haylen.plugins.nativedemo

import dev.haylen.plugin.HaylenPluginContext

// The native views of the demo that the `nativeView` nodes of the GUIs show, the same views as on the other platforms: `video`, the moving island, and `page`, a page of the plugin in a web view, which shows only in the `layered` mode.
object NativeDemoViews {
    fun add(context: HaylenPluginContext) {
        context.views().add("video") { request -> NativeDemoIslandView.make(request, context) }
        context.views().add("page") { request -> NativeDemoPageView.make(request) }
    }
}
