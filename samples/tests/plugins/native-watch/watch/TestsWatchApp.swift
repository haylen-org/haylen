import SwiftUI

// The watch app of the test project, which asks the iPhone app a question and shows the answer of its Lua.
@main
struct TestsWatchApp: App {
    @State private var link = TestsWatchLink()

    var body: some Scene {
        WindowGroup {
            TestsWatchView(link: link)
        }
    }
}
