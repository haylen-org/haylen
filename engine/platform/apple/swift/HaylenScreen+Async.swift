import Foundation

extension HaylenScreen {
    // Ends the screen with a result that encodes to JSON with `JSONEncoder`. Throws the error of the encoder when the result does not encode.
    nonisolated func finish<Result: Encodable>(encoding result: Result) throws {
        finish(try HaylenBridge.jsonObject(result))
    }
}
