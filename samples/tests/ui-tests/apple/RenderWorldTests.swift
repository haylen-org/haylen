import XCTest

// G3D-001: a render world drawn through a 3D camera into the play area, among the canvases of 2D, reports the cubes it drew and those it skipped, on every Apple platform.
class RenderWorldTests: TestProjectCase {
    override var code: String {
        "G3D-001"
    }

    func testTheCubesDrawAndTheCameraSkipsThoseBehindIt() throws {
        waitFor(element(matching: "Drawn [1-9][0-9]*, skipped [1-9][0-9]*, draw calls [1-9][0-9]*"))
        try saveScreenshot("render-worlds")
    }
}
