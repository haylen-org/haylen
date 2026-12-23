import XCTest

// PLG-030: the engine part of the plugin "native-demo", a plugin of the engine contract that the app links in, registers its type as the engine starts it and answers its method through the bridge before the Swift of the plugin, and receives the window of the app from the engine, whether the app built it from its source or linked the binaries of "haylen plugin package".
class EnginePartTests: TestProjectCase {
#if os(macOS)
    static let handles = "Handles: window, view."
#else
    static let handles = "Handles: window, view, viewController, scene."
#endif

    override var code: String {
        "PLG-030"
    }

    func testTheEnginePartStartsAndAnswersThroughTheBridge() throws {
        expectCheck("The engine part of \"native-demo\" started", containing: "native-demo.Engine")
        expectCheck("The engine part answers through the bridge", containing: "The part \"engine\" in C++ answered")
        expectCheck("The engine part receives the window of the app", containing: Self.handles)
        try saveScreenshot("engine-part")
    }
}
