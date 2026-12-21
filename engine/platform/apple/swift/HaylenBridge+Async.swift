import Foundation

extension HaylenBridge {
    // Registers a handler written as an async function on the main actor, whose parameters decode from the JSON of the call and whose result encodes to the JSON of the answer. A thrown HaylenFailure fails the call with its code and data, any other error fails it with the code exception, and the task is cancelled when the app cancels the call or its timeout passes.
    static func register<Params: Decodable, Result: Encodable>(_ method: String, handler: @escaping @MainActor (Params) async throws -> Result) {
        registerCancellableHandler(method, handler: cancellable(handler))
    }

    // Sends an event whose payload encodes to JSON, retained for the first listener of its name when retain is true, and batched with the events of its name in the same frame when batched is true. Throws the error of the encoder when the payload does not encode.
    static func emit<Payload: Encodable>(_ event: String, _ payload: Payload, retain: Bool = false, batched: Bool = false) throws {
        emit(event, payload: try jsonObject(payload), retain: retain, batched: batched)
    }

    static func cancellable<Params: Decodable, Result: Encodable>(_ handler: @escaping @MainActor (Params) async throws -> Result) -> HaylenCancellableHandler {
        return { params, reply in
            let task = Task { @MainActor in
                do {
                    let input = try jsonData(params)
                    let result = try await handler(JSONDecoder().decode(Params.self, from: input))
                    reply(true, try jsonObject(result))
                } catch is CancellationError {
                    return
                } catch let failure as HaylenFailure {
                    var answer: [String: Any] = ["message": failure.message]
                    answer["code"] = failure.code
                    if let data = failure.data {
                        answer["data"] = try? jsonObject(data)
                    }

                    reply(false, answer)
                } catch {
                    reply(false, ["message": String(describing: error), "code": "exception", "data": ["type": String(reflecting: type(of: error))]])
                }
            }

            return { task.cancel() }
        }
    }

    // The helpers for Codable values carry JSON alone, and bytes never travel as text, so `Data` in a result fails the encoding and bytes or data views in the parameters fail the call instead of turning into base64.
    static let bytesMessage = "Bytes and data views travel only in the dictionaries of \"registerHandler\" and its reply, never through the helpers for Codable values, which carry JSON alone."

    static func jsonObject(_ value: some Encodable) throws -> Any {
        let encoder = JSONEncoder()
        encoder.dataEncodingStrategy = .custom { data, encoder in
            throw EncodingError.invalidValue(data, EncodingError.Context(codingPath: encoder.codingPath, debugDescription: bytesMessage))
        }

        return try JSONSerialization.jsonObject(with: encoder.encode(value), options: .fragmentsAllowed)
    }

    static func jsonData(_ params: Any) throws -> Data {
        if (params is [Any] || params is [String: Any]) && !JSONSerialization.isValidJSONObject(params) {
            throw HaylenFailure(bytesMessage, code: "invalidParams")
        }

        return try JSONSerialization.data(withJSONObject: params, options: .fragmentsAllowed)
    }
}
