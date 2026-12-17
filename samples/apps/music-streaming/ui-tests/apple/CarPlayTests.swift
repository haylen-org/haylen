import XCTest

#if os(iOS) && !targetEnvironment(macCatalyst)
// Music Streaming in CarPlay as an audio app, while the phone shows its Home Screen: the car lists the library in tabs, plays a song of an album from the list of its songs, and its Now Playing screen shows the song, pauses, plays and skips. The app plays while the phone shows its Home Screen, so the song that the car started ends by itself and the next one follows it. The system counts an app whose CarPlay scene shows as an app in the front, so the test checks the Home Screen of the phone instead of the state of the app. CarPlay draws the templates of the app in a process of the system, so the test drives the car display through the CarPlay apps of the system. Only the Simulator app attaches the CarPlay display of a simulator, so without one the test is skipped.
class CarPlayTests: HaylenUITestCase {
    static let carPlay = "com.apple.CarPlayApp"
    static let templates = "com.apple.CarPlayTemplateUIHost"
    static let appName = "Music Streaming"
    static let tabs = ["Playlists", "Albums", "Artists", "Genres"]
    static let controls = [
        "Pause": ["Pause", "pause"],
        "Play": ["Play", "play"],
        "Next": ["Next Track", "Next", "Skip Forward", "Fast Forward", "Forward", "nextTrack"],
        "Previous": ["Previous Track", "Previous", "Skip Back", "Rewind", "previousTrack"],
    ]
    // The songs of an album that the test plays through, and the seconds that a paused song must stay.
    static let songCount = 6
    static let pauseCheck: UInt32 = 5
    // The time that a screen of CarPlay takes to slide in and stop.
    static let slideTimeout: TimeInterval = 10
    // The longest song of the library lasts less than a minute and a half, so the next song follows within that time.
    static let songTimeout: TimeInterval = 120

    func testTheCarBrowsesAndPlaysTheLibraryWhileThePhoneShowsItsHomeScreen() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        try XCTSkipIf(carPlay.state == .notRunning, "The device has no CarPlay display. Attach the one of a simulator with I/O > External Displays > CarPlay of the Simulator app.")
        waitFor(element("Your mixes"))
        goHome()

        openApp(in: carPlay)
        let templates = XCUIApplication(bundleIdentifier: Self.templates)
        for tab in Self.tabs {
            waitFor(labeled(tab, in: templates))
        }

        // The albums tab lists the newest albums with their covers, and an album lists its songs, each with its artist and its length.
        let albums = labeled("Albums", in: templates)
        XCTAssertTrue(isShowing(albums, timeout: Self.slideTimeout), "CarPlay must show the tabs of the app.")
        albums.tap()
        waitUntil("CarPlay must show the albums tab after a tap on it.") {
            albums.isSelected
        }
        let album = waitFor(rows(subtitled: ".+ · [0-9]{4}", in: templates).firstMatch)
        let albumTitle = title(of: album, in: templates)
        album.tap()
        waitFor(templates.navigationBars[albumTitle])
        let songs = rows(subtitled: ".+ · [0-9]+:[0-9]{2}", in: templates)
        waitUntil("The album \"\(albumTitle)\" must list its songs.") {
            songs.count >= Self.songCount
        }
        let titles = templates.staticTexts.matching(identifier: "CPListItemTitle").allElementsBoundByIndex.map(\.label)

        // The song that the car plays shows on its Now Playing screen. CarPlay animates the time of a song that plays, so a tap there returns only once the tap of XCUITest gave up waiting for the screen to settle, while the songs go on, and the test follows the song that shows. The album plays from its first song, so the songs after it last through those waits.
        songs.element(boundBy: 0).tap()
        let first = try playingIndex(of: titles, in: templates, from: 0)

        // The buttons of the Now Playing screen reach the player of the app: pause holds the song, next and previous move along the album while it holds, and play goes on.
        control("Pause", in: templates).tap()
        waitFor(control("Play", in: templates))
        let paused = try playingIndex(of: titles, in: templates, from: first)
        XCTAssertLessThan(paused, titles.count - 1, "The album must hold a song after the one that the car paused.")
        sleep(Self.pauseCheck)
        XCTAssertEqual(try playingIndex(of: titles, in: templates, from: first), paused, "A paused song must stay on the Now Playing screen.")
        control("Next", in: templates).tap()
        nowPlaying(titles[paused + 1], in: templates)
        control("Previous", in: templates).tap()
        nowPlaying(titles[paused], in: templates)
        control("Play", in: templates).tap()

        // The song plays to its end while the phone shows its Home Screen, and the player goes on to the songs after it by itself.
        waitUntil("The song \"\(titles[paused])\" must play to its end in the background, and a song after it must follow.", timeout: Self.songTimeout) {
            titles.indices.dropFirst(paused + 1).contains { isNowPlaying(titles[$0], in: templates) }
        }
        // The icon of the app on the Home Screen of the phone takes a tap only while the Home Screen shows.
        XCTAssertTrue(Self.system.icons[Self.appName].isHittable, "The phone must show its Home Screen while the car plays the app.")
    }

    // CarPlay keeps showing the last app it opened, so each test leaves it on its home screen of apps.
    override func tearDownApp() throws {
        let carPlay = XCUIApplication(bundleIdentifier: Self.carPlay)
        if carPlay.state != .notRunning {
            showHomeScreen(of: carPlay)
        }
        try super.tearDownApp()
    }

    func openApp(in carPlay: XCUIApplication) {
        showHomeScreen(of: carPlay)
        labeled(Self.appName, in: carPlay).tap()
    }

    // The home button of the status bar of CarPlay leaves an app for the home screen of apps or the Dashboard, whichever showed last, and moves between the two.
    func showHomeScreen(of carPlay: XCUIApplication) {
        let icon = labeled(Self.appName, in: carPlay)
        for _ in 0..<2 where !isShowing(icon, timeout: 5) {
            carPlay.descendants(matching: .any)["CARStatusBarHomeButton"].tap()
        }
        waitUntil("CarPlay must show its home screen of apps with the icon of the app.") {
            icon.exists && icon.isHittable
        }
    }

    // A screen of CarPlay slides in, so its elements take a tap only once it stopped.
    func isShowing(_ element: XCUIElement, timeout: TimeInterval) -> Bool {
        let shown = XCTNSPredicateExpectation(predicate: NSPredicate(format: "exists == true AND hittable == true"), object: element)
        return XCTWaiter.wait(for: [shown], timeout: timeout) == .completed
    }

    // The subtitles of the rows of a list whose text matches the pattern, such as the artist and the year of an album, which stand for their rows.
    func rows(subtitled pattern: String, in templates: XCUIApplication) -> XCUIElementQuery {
        templates.staticTexts.matching(NSPredicate(format: "identifier == 'CPListItemSubtitle' AND label MATCHES %@", pattern))
    }

    // The title of a row of a list, which CarPlay draws right above its subtitle.
    func title(of subtitle: XCUIElement, in templates: XCUIApplication) -> String {
        let frame = subtitle.frame
        let titles = templates.staticTexts.matching(identifier: "CPListItemTitle").allElementsBoundByIndex
        let title = titles.first { abs($0.frame.minX - frame.minX) < 1 && $0.frame.maxY <= frame.minY + 1 && frame.minY - $0.frame.maxY < 8 }
        return title?.label ?? ""
    }

    // The place in the album of the song that the Now Playing screen shows, at the place of the first song or after it.
    func playingIndex(of titles: [String], in templates: XCUIApplication, from first: Int, timeout: TimeInterval = HaylenUITestCase.timeout) throws -> Int {
        var shown: Int?
        waitUntil("The Now Playing screen of the car shows no song of the album from \"\(titles[first])\" on.", timeout: timeout) {
            shown = titles.indices.dropFirst(first).first { isNowPlaying(titles[$0], in: templates) }
            return shown != nil
        }
        return try XCTUnwrap(shown)
    }

    func isNowPlaying(_ title: String, in templates: XCUIApplication) -> Bool {
        templates.staticTexts.matching(NSPredicate(format: "label == %@ AND identifier != 'CPListItemTitle'", title)).firstMatch.exists
    }

    // The title of the song on the Now Playing screen, which is no row of a list.
    @discardableResult
    func nowPlaying(_ title: String, in templates: XCUIApplication, timeout: TimeInterval = HaylenUITestCase.timeout) -> XCUIElement {
        let text = templates.staticTexts.matching(NSPredicate(format: "label == %@ AND identifier != 'CPListItemTitle'", title)).firstMatch
        return waitFor(text, timeout: timeout)
    }

    // The buttons of the Now Playing screen by the names that CarPlay gives them.
    func control(_ name: String, in templates: XCUIApplication) -> XCUIElement {
        let names = Self.controls[name] ?? [name]
        return templates.buttons.matching(NSPredicate(format: "label IN %@ OR identifier IN %@", names, names)).firstMatch
    }

    func labeled(_ label: String, in root: XCUIApplication) -> XCUIElement {
        root.descendants(matching: .any).matching(NSPredicate(format: "label == %@", label)).firstMatch
    }
}
#endif
