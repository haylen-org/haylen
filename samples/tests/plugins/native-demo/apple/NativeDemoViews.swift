// The native views of the demo that the `nativeView` nodes of the GUIs show, `video`, the moving island, `page`, a page of the plugin in a web view, and `rows`, a list that the system scrolls, which both show only in the `layered` mode.
@MainActor
enum NativeDemoViews {
    static func add(_ context: HaylenPluginContext) {
        context.views.add("video") { request in
            NativeDemoIslandView.make(request, context: context)
        }
        context.views.add("page") { request in
            NativeDemoPageView.make(request)
        }
        context.views.add("rows") { request in
            NativeDemoRowsView.make(request)
        }
    }
}
