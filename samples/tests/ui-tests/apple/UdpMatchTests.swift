import XCTest

#if os(iOS)
// NET-013: a match over UDP with the server of "ui-tests/server", which "haylen app test" plays on the Mac that runs the tests. The app joins again as the same player after it spent longer in the background than the server waits for a silent player. A simulator reaches the server at the address of the Mac itself, and a physical device has no address of it.
class UdpMatchTests: TestProjectCase {
    static let player = "A player of the match"
    static let messages = "Messages in order"
    // The messages of the server that show that the match goes on, about two seconds of it.
    static let moreMessages = 20
    // The time that the app is suspended, longer than the 10 seconds after which the server ends the connection of a silent player and shorter than the 60 seconds in which it takes the player back.
    static let away: TimeInterval = 20

    override var code: String {
        "NET-013"
    }

    override var launchArguments: [String] {
        super.launchArguments + ["--match-server", "127.0.0.1:7400"]
    }

    func testThePlayerComesBackToTheMatchFromTheBackground() throws {
#if targetEnvironment(simulator)
        let joined = expectCheck(Self.player, containing: "Joins: 1.")
        try expectMoreMessages()
        goHome()

        // The app keeps its place in the match for as long as the system still runs it, so the time away starts once it is suspended.
        guard app.wait(for: .runningBackgroundSuspended, timeout: Self.timeout) else {
            throw XCTSkip("This simulator keeps the app running in the background, which a device suspends, so the player never leaves the match.")
        }

        Thread.sleep(forTimeInterval: Self.away)
        app.activate()
        expectCheck(Self.player, containing: "Joins: 2.")
        XCTAssertEqual(check(Self.player).label, joined.replacingOccurrences(of: "Joins: 1.", with: "Joins: 2."), "The app joined the match as another player.")
        try expectMoreMessages()
#else
        throw XCTSkip("Only a simulator has an address of the Mac that runs the tests, whose server plays the match.")
#endif
    }

    // Waits until the server sent more messages back than the check counts now, all of them in order.
    func expectMoreMessages() throws {
        let before = try messagesBack()
        waitUntil("The server sends no more messages back after \(before) of them.") {
            (try? messagesBack()).map { $0 >= before + Self.moreMessages } ?? false
        }
    }

    func messagesBack() throws -> Int {
        let line = expectCheck(Self.messages, containing: "Messages back: ")
        let count = try XCTUnwrap(line.components(separatedBy: "Messages back: ").last?.prefix { $0.isNumber })
        return try XCTUnwrap(Int(count), "The check counts no messages. It reads \"\(line)\".")
    }
}
#endif
