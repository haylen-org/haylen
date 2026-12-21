import XCTest

// Runs a benchmark of the engine in the test app on an iPhone or an iPad of AWS Device Farm, whose hosts start apps only through XCTest and read no container of an app. The file "benchmark-runs.json" that "haylen engine bench" writes next to this test names the arguments of each run and the file of results that the app shows, and the test prints the exit status and the rows of each run after a marker, which the command reads from the log of the job.
@MainActor
final class BenchmarkTests: HaylenUiTestCase {
    struct Runs: Decodable {
        let results: String
        let runs: [[String]]
    }

    // The bound of one run, which ends far sooner.
    static let runSeconds: TimeInterval = 3600

    // Each run launches the app with arguments of its own.
    override var launchesApp: Bool {
        false
    }

    func testBenchmark() throws {
        let url = try XCTUnwrap(Bundle(for: BenchmarkTests.self).url(forResource: "benchmark-runs", withExtension: "json"), "Run the benchmark with \"haylen engine bench\", which names its runs.")
        let runs = try JSONDecoder().decode(Runs.self, from: Data(contentsOf: url))
        for (index, arguments) in runs.runs.enumerated() {
            app.launchArguments = ["--show-results", runs.results] + arguments
            app.launch()
            let status = app.staticTexts["status"]
            XCTAssertTrue(status.waitForExistence(timeout: Self.runSeconds), "The benchmark did not end within an hour.")
            print("haylen-benchmark-status \(index) \(status.label)")
            for line in app.staticTexts["results"].label.split(separator: "\n") {
                print("haylen-benchmark-row \(index) \(line)")
            }

            app.terminate()
        }
    }
}
