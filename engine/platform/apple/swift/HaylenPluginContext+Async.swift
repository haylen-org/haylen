import Foundation

extension HaylenPluginContext {
    // Answers <id>.<method> with an async function on the main actor, whose parameters decode from the JSON of the call and whose result encodes to the JSON of the answer. A thrown HaylenFailure fails the call with its code and data, any other error fails it with the code exception, and the task is cancelled when the app cancels the call or its timeout passes.
    @discardableResult
    func addHandler<Params: Decodable, Result: Encodable>(_ method: String, handler: @escaping @MainActor (Params) async throws -> Result) -> HaylenConnection {
        addHandler(method, handler: HaylenBridge.cancellable(handler))
    }

    // Opens the screen `<id>.<name>` with an opener on the main actor, whose parameters decode from the JSON of the app with `JSONDecoder`, and which shows its UI through the screen. A thrown `HaylenFailure` fails the screen with its code and data, and any other error fails it with the code `exception`.
    @discardableResult
    func addScreen<Params: Decodable>(_ name: String, opener: @escaping @MainActor (Params, HaylenScreen) throws -> Void) -> HaylenConnection {
        addScreen(name) { params, screen in
            do {
                let input = try HaylenBridge.jsonData(params)
                try opener(JSONDecoder().decode(Params.self, from: input), screen)
            } catch let failure as HaylenFailure {
                screen.fail(failure.message, code: failure.code, data: failure.data.flatMap { try? HaylenBridge.jsonObject($0) })
            } catch {
                screen.fail(String(describing: error), code: "exception", data: ["type": String(reflecting: type(of: error))])
            }
        }
    }

    // Sends the event <id>.<event> with a payload that encodes to JSON, as the options say. Throws the error of the encoder when the payload does not encode.
    func emit<Payload: Encodable>(_ event: String, _ payload: Payload, options: HaylenEmitOptions = []) throws {
        emit(event, payload: try HaylenBridge.jsonObject(payload), options: options)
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
