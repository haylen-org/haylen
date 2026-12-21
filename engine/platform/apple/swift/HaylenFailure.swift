import Foundation

// A failure that a Swift handler throws to fail its call with a code that tells failures apart and data for the app.
struct HaylenFailure: Error {
    let message: String
    let code: String?
    let data: (any Encodable & Sendable)?

    init(_ message: String, code: String? = nil, data: (any Encodable & Sendable)? = nil) {
        self.message = message
        self.code = code
        self.data = data
    }
}
