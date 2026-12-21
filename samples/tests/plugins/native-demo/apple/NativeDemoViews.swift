// The native views of the demo that the `nativeView` nodes of the GUIs show, the same views as on the other platforms: `video`, the moving island, and `page`, a page of the plugin in a web view, which shows only in the `layered` mode.
@MainActor
enum NativeDemoViews {
    static func add(_ context: HaylenPluginContext) {
        context.views.add("video") { request in
            NativeDemoIslandView.make(request, context: context)
        }
        context.views.add("page") { request in
            NativeDemoPageView.make(request)
        }
    }
}
