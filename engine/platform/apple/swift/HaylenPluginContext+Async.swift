import Foundation

extension HaylenPluginContext {
    // Registers the handler of <id>.<method> written as an async function, like HaylenBridge.register.
    func register<Params: Decodable, Result: Encodable>(_ method: String, handler: @escaping @MainActor (Params) async throws -> Result) {
        registerCancellableHandler(method, handler: HaylenBridge.cancellable(handler))
    }

    // Registers the screen `<id>.<name>` with a handler on the main actor, whose parameters decode from the JSON of the app with `JSONDecoder`, and which shows its UI through the screen. A thrown `HaylenFailure` fails the screen with its code and data, and any other error fails it with the code `exception`.
    func registerScreen<Params: Decodable>(_ name: String, handler: @escaping @MainActor (Params, HaylenScreen) throws -> Void) {
        registerScreen(name) { params, screen in
            do {
                let input = try HaylenBridge.jsonData(params)
                try handler(JSONDecoder().decode(Params.self, from: input), screen)
            } catch let failure as HaylenFailure {
                screen.fail(failure.message, code: failure.code, data: failure.data.flatMap { try? HaylenBridge.jsonObject($0) })
            } catch {
                screen.fail(String(describing: error), code: "exception", data: ["type": String(reflecting: type(of: error))])
            }
        }
    }

    // Sends the event <id>.<event> with a payload that encodes to JSON, retained for the first listener of its name when retain is true, and batched with the events of its name in the same frame when batched is true. Throws the error of the encoder when the payload does not encode.
    func emit<Payload: Encodable>(_ event: String, _ payload: Payload, retain: Bool = false, batched: Bool = false) throws {
        emit(event, payload: try HaylenBridge.jsonObject(payload), retain: retain, batched: batched)
    }

    // Checks that the app holds what the plugin needs, such as `.usageDescription("NSCameraUsageDescription")`, before the plugin calls the system API that needs it. Throws a `HaylenFailure` with the code `unsupported`, whose data lists each missing requirement in `missing` as `{kind, name, file, snippet}`, after it logged each missing one once.
    func require(_ requirements: HaylenRequirement...) throws {
        do {
            try self.requirements.require(requirements)
        } catch {
            let failure = (error as NSError).userInfo
            throw HaylenFailure(failure["message"] as? String ?? error.localizedDescription, code: "unsupported", data: failure["data"] as? [String: [[String: String]]])
        }
    }
}
