import Foundation

// Native part of the plugin `platform-handlers` on Apple platforms, with async Swift handlers: a greeting, a typed refusal, a thrown error and a slow call that reports its cancellation.
@objc(PlatformHandlersPlugin)
final class PlatformHandlersPlugin: NSObject, HaylenPlugin {
    struct Greeting: Decodable {
        let name: String
    }

    struct Answer: Encodable {
        let greeting: String
        let language: String
    }

    struct Nothing: Codable {}

    func start(with context: HaylenPluginContext) {
        context.addHandler("greet") { (params: Greeting) async throws -> Answer in
            try await Task.sleep(nanoseconds: 50_000_000)
            return Answer(greeting: "Hello, \(params.name)", language: "Swift")
        }
        context.addHandler("refuse") { (_: Nothing) async throws -> Nothing in
            throw HaylenFailure("Swift refused on purpose.", code: "refused", data: ["reason": "requested"])
        }
        context.addHandler("explode") { (_: Nothing) async throws -> Nothing in
            throw CocoaError(.featureUnsupported)
        }
        context.addHandler("slow") { (_: Nothing) async throws -> Nothing in
            do {
                try await Task.sleep(nanoseconds: 60_000_000_000)
            } catch {
                context.emit("cancelled", payload: ["language": "Swift"], options: [])
                throw error
            }
            return Nothing()
        }
    }
}
