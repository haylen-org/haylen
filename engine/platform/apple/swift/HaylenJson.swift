import Foundation

// The conversions between Codable values and the JSON objects that the platform bridge carries, which the async helpers of the plugin context and of its screens use.
enum HaylenJson {
    // The helpers for Codable values carry JSON alone, and bytes never travel as text, so `Data` in a result fails the encoding and bytes or data views in the parameters fail the call instead of turning into base64.
    static let bytesMessage = "Bytes and data views travel only in the dictionaries of \"addHandler\" with a reply, never through the helpers for Codable values, which carry JSON alone."

    // A handler that runs an async function on the main actor, whose parameters decode from the JSON of the call and whose result encodes to the JSON of the answer. A thrown HaylenFailure fails the call with its code and data, any other error fails it with the code exception, and the task is cancelled when the app cancels the call or its timeout passes.
    static func handler<Params: Decodable, Result: Encodable>(_ handler: @escaping @MainActor (Params) async throws -> Result) -> HaylenHandler {
        return { params, reply in
            let task = Task { @MainActor in
                do {
                    let input = try data(params)
                    let result = try await handler(JSONDecoder().decode(Params.self, from: input))
                    reply(true, try object(result))
                } catch is CancellationError {
                    return
                } catch let failure as HaylenFailure {
                    var answer: [String: Any] = ["message": failure.message]
                    answer["code"] = failure.code
                    if let data = failure.data {
                        answer["data"] = try? object(data)
                    }

                    reply(false, answer)
                } catch {
                    reply(false, ["message": String(describing: error), "code": "exception", "data": ["type": String(reflecting: type(of: error))]])
                }
            }

            return { task.cancel() }
        }
    }

    static func object(_ value: some Encodable) throws -> Any {
        let encoder = JSONEncoder()
        encoder.dataEncodingStrategy = .custom { data, encoder in
            throw EncodingError.invalidValue(data, EncodingError.Context(codingPath: encoder.codingPath, debugDescription: bytesMessage))
        }

        return try JSONSerialization.jsonObject(with: encoder.encode(value), options: .fragmentsAllowed)
    }

    static func data(_ params: Any) throws -> Data {
        if (params is [Any] || params is [String: Any]) && !JSONSerialization.isValidJSONObject(params) {
            throw HaylenFailure(bytesMessage, code: "invalidParams")
        }

        return try JSONSerialization.data(withJSONObject: params, options: .fragmentsAllowed)
    }
}
