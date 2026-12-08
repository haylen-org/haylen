import XCTest

// G3D-001: rings of cubes in a render world, drawn through the 3D camera of the play area among the canvases of 2D, report the cubes the camera drew, those it skipped and the draw calls of the frame, on every Apple platform.
class RenderWorldTests: TestProjectCase {
    override var code: String {
        "G3D-001"
    }

    func testTheCubesDrawThroughTheCameraOfThePlayArea() throws {
        waitFor(element(matching: "Cubes 48, drawn [1-9][0-9]*, skipped [0-9]+, draw calls [1-9][0-9]*"))
        try saveScreenshot("render-worlds")
    }
}
