import Foundation

extension HaylenScreen {
    // Ends the screen with a result that encodes to JSON with `JSONEncoder`. A result that does not encode fails the screen with the code `exception`, so the app always hears the end.
    nonisolated func finish<Result: Encodable>(encoding result: Result) {
        do {
            finish(try HaylenJson.object(result))
        } catch {
            fail(error)
        }
    }

    // Ends the screen with an error, a `HaylenFailure` with its code and data and any other error with the code `exception`.
    nonisolated func fail(_ error: any Error) {
        if let failure = error as? HaylenFailure {
            fail(failure.message, code: failure.code, data: failure.data.flatMap { try? HaylenJson.object($0) })
        } else {
            fail(String(describing: error), code: "exception", data: ["type": String(reflecting: type(of: error))])
        }
    }
}
