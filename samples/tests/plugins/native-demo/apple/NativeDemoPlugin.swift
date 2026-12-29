import Foundation
import ImageIO
import SwiftUI
import UserNotifications

#if os(macOS)
import AppKit
#else
import UIKit
#endif

// Native part of the Native Demo plugin on iOS, iPadOS, Mac Catalyst, tvOS, visionOS and macOS, built on the frameworks of the system alone, with the simulations of SDKs in `NativeDemoDevice` and `NativeDemoStore`. The runtime creates it by the class name that `plugin.json` gives and starts it while the app launches, and the plugin becomes the delegate of the notification center there, before launching ends, so the tap on a notification that launched the app reaches it.
@objc(NativeDemoPlugin)
final class NativeDemoPlugin: NSObject, HaylenPlugin, UNUserNotificationCenterDelegate {
    struct Empty: Codable {}

    struct Compute: Decodable {
        let limit: Int
    }

    struct Computed: Encodable {
        let primes: Int
        let thread: String
        let detail: String
        let language: String
    }

    struct Failure: Encodable {
        let reason: String
        let language: String
    }

    struct Wait: Decodable {
        let token: Int
    }

    struct Ticks: Decodable {
        let enabled: Bool
        let interval: Double
    }

    struct Ticking: Encodable {
        let enabled: Bool
        let interval: Double
    }

    struct Banner: Decodable {
        let anchor: String
        let reserve: Bool
    }

    struct Visibility: Decodable {
        let visible: Bool
    }

    struct BannerState: Encodable {
        let anchor: String
        let reserve: Bool
        let visible: Bool
    }

    struct Screen: Decodable {
        let title: String?
    }

    struct Closed: Encodable {
        let seconds: Double
    }

    struct Picked: Encodable {
        let name: String
    }

    struct Burst: Decodable {
        let count: Int
        let ticks: Int
    }

    struct Bursting: Encodable {
        let count: Int
        let ticks: Int
        let language: String
    }

    struct VideoStarted: Encodable {
        let width: Int
        let height: Int
        let fps: Int
        let format: String
        let thread: String
        let buffers: String
        let language: String
    }

    struct Tone: Decodable {
        let frequency: Double?
    }

    struct ToneStarted: Encodable {
        let frequency: Double
        let sampleRate: Int
        let channels: Int
        let format: String
        let language: String
    }

    struct Confirm: Decodable {
        let title: String
        let question: String
    }

    struct Confirmed: Encodable {
        let confirmed: Bool
        let via: String
        let language: String
    }

    struct Notify: Decodable {
        let seconds: Double
        let title: String
        let body: String
    }

    struct Scheduled: Encodable {
        let identifier: String
        let seconds: Double
        let language: String
    }

    struct Dependency: Decodable {
        let text: String
    }

    struct Described: Encodable {
        let text: String
        let language: String
    }

    struct Met: Encodable {
        let met: Bool
        let language: String
    }

    private nonisolated static let language = "Swift"
    private static var frames = 0

    // The notifications of the plugin carry this prefix in their identifiers, so the plugin answers for its own notifications alone.
    private nonisolated static let notificationPrefix = "native-demo."

    private var context: HaylenPluginContext!
    private var ticker: Timer?
    private var ticks = 0
    private var bursts: Timer?
    private var burst = (count: 0, ticks: 0, tick: 0)
    private var banner: NativeDemoBanner?
    private var bannerState = BannerState(anchor: "bottom", reserve: false, visible: false)
    private var bannerTaps = 0
    private var lastError: [String: Any]?
    private var video: NativeDemoVideo?
    private var tone: NativeDemoTone?
    private var access: NativeDemoAccess!
    private var device: NativeDemoDevice?
    private var gamepad: NativeDemoGamepad?
    private let store = NativeDemoStore()
    #if !os(macOS)
    // The hold of the engine that the launch argument "--hold-engine" asks for, which starts the app without a window before the scene of its window connects, as the scene of a car display does.
    private var engineHold: HaylenEngineHold?
    // The background task that the launch argument "--background-task" starts as the app finishes launching, as the system wakes an app for a task of BGTaskScheduler.
    private var backgroundTask: HaylenBackgroundTask?
    #endif
    #if os(iOS) && !targetEnvironment(macCatalyst)
    // The bar that the launch argument "--reader-bar=" shows, whose buttons ask the elements of the GUI to scroll as VoiceOver does.
    private var readerBar: NativeDemoReaderBar?
    #endif

    func start(with context: HaylenPluginContext) {
        self.context = context
        let access = NativeDemoAccess(context: context)
        self.access = access
        let device = NativeDemoDevice(context: context, access: access)
        device.register()
        self.device = device
        let gamepad = NativeDemoGamepad()
        gamepad.register(context, language: Self.language)
        self.gamepad = gamepad
        store.register(context)
        registerCalls(context)
        registerBytes(context)
        registerEvents(context)
        registerStreams(context)
        registerBanner(context)
        registerScreens(context)
        registerNotifications(context)
        registerRequirements(context)
        registerDependency(context)
        NativeDemoViews.add(context)
        // The process goes on when an app stops, so the plugin ends what that app started.
        context.on("appStopping") { [unowned self] _ in
            self.stopWork()
        }
        // The error screen of the app shows this error. The plugin keeps it and hands it to the next app when that app sends `start`.
        context.on("appErrorRaised") { fields in
            self.lastError = ["message": fields["message"] ?? "", "file": fields["file"] ?? "", "line": fields["line"] ?? 0, "language": Self.language]
        }
        context.emit("loaded", payload: ["language": Self.language, "platform": Self.platform], options: .retain)
    }

    private func registerCalls(_ context: HaylenPluginContext) {
        // A handler of the Objective-C API answers any JSON value on the main queue.
        context.addHandler("echo") { params, reply in
            let value = (params as? [String: Any])?["value"] ?? NSNull()
            reply(true, ["echo": value, "thread": Thread.isMainThread ? "main" : "background", "language": Self.language])

            return nil
        }

        context.addHandler("compute") { (params: Compute) async throws -> Computed in
            await withCheckedContinuation { continuation in
                DispatchQueue.global(qos: .userInitiated).async {
                    let primes = Self.countPrimes(below: params.limit)
                    let queue = String(cString: __dispatch_queue_get_label(nil))
                    continuation.resume(returning: Computed(primes: primes, thread: Thread.isMainThread ? "main" : "background", detail: "the dispatch queue \"" + queue + "\"", language: Self.language))
                }
            }
        }

        // The app that the plugin starts without a window reports what it does, which the UI tests of iOS read in the window once it joins the app.
        context.addHandler("engineReport") { _, reply in
            reply(true, [String: Any]())

            return nil
        }

        context.addHandler("fail") { (_: Empty) async throws -> Empty in
            throw HaylenFailure("The native demo failed on purpose.", code: "demoFailure", data: Failure(reason: "requested", language: Self.language))
        }

        // The call never answers by itself, so only a cancel or a timeout of the app ends the wait, and the plugin tells the app that it heard it. The wait is a stream that never yields, which ends once the task of the call is cancelled, since a sleep of the longest duration ends at once on iOS 17.
        context.addHandler("wait") { (params: Wait) async throws -> Empty in
            let (never, continuation) = AsyncStream<Never>.makeStream()
            for await _ in never {}
            continuation.finish()
            context.emit("waitCancelled", payload: ["token": params.token, "language": Self.language], options: [])
            throw CancellationError()
        }

        context.addHandler("parameters") { _, reply in
            reply(true, context.parameters)

            return nil
        }

        // Every app that loads the Lua API sends `start`, and the plugin hands it the error that stopped the app before it in the process.
        context.addHandler("start") { [unowned self] (_: Empty) async throws -> Empty in
            if let failure = self.lastError {
                context.emit("lastError", payload: failure, options: .retain)
                self.lastError = nil
            }
            return Empty()
        }
    }

    private func stopWork() {
        stopTicking()
        stopBursts()
        video?.stop()
        video = nil
        tone?.stop()
        tone = nil
        banner?.remove()
        banner = nil
        device?.stop()
        gamepad?.hide()
    }

    // Bytes cross as `Data` in the dictionaries of the Objective-C API of the context, since the helpers for Codable values carry JSON alone.
    private func registerBytes(_ context: HaylenPluginContext) {
        context.addHandler("echoBytes") { params, reply in
            guard let data = (params as? [String: Any])?["data"] as? Data else {
                reply(false, ["message": "The method \"echoBytes\" needs bytes.", "code": "invalidParams"])
                return nil
            }
            reply(true, ["data": data, "size": data.count, "thread": Thread.isMainThread ? "main" : "background", "language": Self.language])

            return nil
        }

        // The frame goes out in a data view whose memory the app uploads into a texture in place, and ARC gives the reference of Swift back once the reply was sent.
        context.addHandler("captureFrame") { params, reply in
            let values = params as? [String: Any]
            let width = values?["width"] as? Int ?? 0
            let height = values?["height"] as? Int ?? 0
            guard (1...2048).contains(width), (1...2048).contains(height), let frame = VarnDataView(length: UInt(width * height * 4)), let pixels = frame.bytes else {
                reply(false, ["message": "The method \"captureFrame\" needs a width and a height from 1 to 2048.", "code": "invalidParams"])
                return nil
            }
            Self.frames += 1
            Self.fillFrame(pixels.assumingMemoryBound(to: UInt8.self), width: width, height: height, index: Self.frames)
            reply(true, ["frame": frame, "width": width, "height": height, "index": Self.frames, "language": Self.language])

            return nil
        }

        // The view of the app arrives as a VarnDataView over the same memory, which Swift reads and marks in place.
        context.addHandler("checksumView") { params, reply in
            guard let view = (params as? [String: Any])?["view"] as? VarnDataView else {
                reply(false, ["message": "The method \"checksumView\" needs a data view.", "code": "invalidParams"])
                return nil
            }
            let bytes = UnsafeMutableRawBufferPointer(start: view.bytes, count: Int(view.length))
            let checksum = bytes.reduce(UInt32(0)) { $0 &+ UInt32($1) }
            let mark = Array("NATIVE".utf8)
            if bytes.count >= mark.count {
                bytes.copyBytes(from: mark)
            }
            reply(true, ["checksum": checksum, "size": bytes.count, "mark": "NATIVE", "language": Self.language])

            return nil
        }

        context.addHandler("generatedImage") { params, reply in
            let values = params as? [String: Any]
            let width = values?["width"] as? Int ?? 0
            let height = values?["height"] as? Int ?? 0
            guard (1...2048).contains(width), (1...2048).contains(height), let png = Self.drawPicture(width: width, height: height) else {
                reply(false, ["message": "The method \"generatedImage\" needs a width and a height from 1 to 2048.", "code": "invalidParams"])
                return nil
            }
            reply(true, ["png": png, "width": width, "height": height, "drawnWith": "CoreGraphics and ImageIO", "language": Self.language])

            return nil
        }
    }

    // The picture pushes BGRA pixel buffers into the video stream `island` and the tone pushes floats into the audio stream `tone`, each from a dispatch queue of its own, which the app reads through `handle:videoStream` and `handle:audioStream`.
    private func registerStreams(_ context: HaylenPluginContext) {
        context.addHandler("startVideo") { [unowned self] (_: Empty) async throws -> VideoStarted in
            guard let stream = context.openVideoStream("island", options: HaylenVideoStream.Options(format: .BGRA8, width: NativeDemoVideo.width, height: NativeDemoVideo.height)) else {
                throw HaylenFailure("The video stream \"island\" did not open.", code: "streamFailed")
            }
            self.video?.stop()
            self.video = NativeDemoVideo(stream: stream)
            return VideoStarted(width: NativeDemoVideo.width, height: NativeDemoVideo.height, fps: NativeDemoVideo.fps, format: "BGRA", thread: "a dispatch queue", buffers: "pixelBuffer", language: Self.language)
        }

        context.addHandler("stopVideo") { [unowned self] (_: Empty) async throws -> Empty in
            self.video?.stop()
            self.video = nil
            return Empty()
        }

        context.addHandler("startTone") { [unowned self] (params: Tone) async throws -> ToneStarted in
            guard let stream = context.openAudioStream("tone", options: HaylenAudioStream.Options(sampleRate: NativeDemoTone.sampleRate, channels: 1, format: .float32, capacity: NativeDemoTone.sampleRate)) else {
                throw HaylenFailure("The audio stream \"tone\" did not open.", code: "streamFailed")
            }
            let frequency = params.frequency ?? 440
            self.tone?.stop()
            self.tone = NativeDemoTone(frequency: frequency, stream: stream)
            return ToneStarted(frequency: frequency, sampleRate: NativeDemoTone.sampleRate, channels: 1, format: "float32", language: Self.language)
        }

        context.addHandler("stopTone") { [unowned self] (_: Empty) async throws -> Empty in
            self.tone?.stop()
            self.tone = nil
            return Empty()
        }
    }

    private func registerEvents(_ context: HaylenPluginContext) {
        context.addHandler("burst") { [unowned self] (params: Burst) async throws -> Bursting in
            self.startBursts(count: params.count, ticks: params.ticks)
            return Bursting(count: params.count, ticks: params.ticks, language: Self.language)
        }

        context.addHandler("ticks") { [unowned self] (params: Ticks) async throws -> Ticking in
            self.stopTicking()
            if params.enabled {
                self.ticks = 0
                let timer = Timer(timeInterval: params.interval, target: self, selector: #selector(self.tick), userInfo: nil, repeats: true)
                RunLoop.main.add(timer, forMode: .common)
                self.ticker = timer
            }
            return Ticking(enabled: params.enabled, interval: params.interval)
        }
    }

    @objc private func tick() {
        ticks += 1
        context.emit("tick", payload: ["count": ticks, "thread": Thread.isMainThread ? "main" : "background", "language": Self.language], options: [])
    }

    private func stopTicking() {
        ticker?.invalidate()
        ticker = nil
    }

    // Sends `count` batched events 30 times per second for `ticks` ticks, which reach the app as one list per frame, and then `burstDone`.
    private func startBursts(count: Int, ticks: Int) {
        stopBursts()
        burst = (count: count, ticks: ticks, tick: 0)
        let timer = Timer(timeInterval: 1.0 / 30.0, target: self, selector: #selector(sendBurst), userInfo: nil, repeats: true)
        RunLoop.main.add(timer, forMode: .common)
        bursts = timer
    }

    @objc private func sendBurst() {
        for index in 0..<burst.count {
            context.emit("burst", payload: ["tick": burst.tick, "index": index, "language": Self.language], options: .batched)
        }
        burst.tick += 1
        if burst.tick == burst.ticks {
            stopBursts()
            context.emit("burstDone", payload: ["events": burst.count * burst.ticks, "ticks": burst.ticks, "language": Self.language], options: [])
        }
    }

    private func stopBursts() {
        bursts?.invalidate()
        bursts = nil
    }

    private func registerBanner(_ context: HaylenPluginContext) {
        context.addHandler("showBanner") { [unowned self] (params: Banner) async throws -> BannerState in
            guard let anchor = ["top": HaylenPlacement.Anchor.top, "bottom": .bottom][params.anchor] else {
                throw HaylenFailure("The anchor of the banner is \"top\" or \"bottom\", not \"\(params.anchor)\".", code: "invalidAnchor")
            }
            let placement = HaylenPlacement(anchor: anchor)
            placement.reserve = params.reserve
            placement.width = NativeDemoBanner.width
            placement.height = NativeDemoBanner.height
            if let banner = self.banner {
                banner.place(placement)
            } else {
                let text = context.parameters["greeting"] as? String ?? ""
                self.banner = NativeDemoBanner(text: text, color: try Self.color(of: context), overlay: context.overlay, placement: placement) { [unowned self] in
                    self.bannerTaps += 1
                    context.emit("bannerTapped", payload: ["count": self.bannerTaps, "language": Self.language], options: [])
                }
            }
            self.bannerState = BannerState(anchor: params.anchor, reserve: params.reserve, visible: self.banner?.isVisible ?? false)
            return self.bannerState
        }

        context.addHandler("setBannerVisible") { [unowned self] (params: Visibility) async throws -> BannerState in
            guard let banner = self.banner else {
                throw HaylenFailure("No banner shows. Call \"showBanner\" first.", code: "noBanner")
            }
            banner.isVisible = params.visible
            self.bannerState = BannerState(anchor: self.bannerState.anchor, reserve: self.bannerState.reserve, visible: params.visible)
            return self.bannerState
        }

        context.addHandler("removeBanner") { [unowned self] (_: Empty) async throws -> Empty in
            self.banner?.remove()
            self.banner = nil
            return Empty()
        }
    }

    // The native screen and the file picker cover the app themselves while they show, so the app stands still and stays silent until they close, and the engine covers the app for the screens of the plugin. The view controller of the context is the topmost one, so they present over UI that already shows.
    private func registerScreens(_ context: HaylenPluginContext) {
        context.addHandler("showScreen") { (params: Screen) async throws -> Closed in
            let started = Date()
            let color = try Self.color(of: context)
            #if os(macOS)
            guard let window = context.window else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let cover = context.coverApp()
            defer { cover.release() }
            await NativeDemoScreen.show(title: params.title ?? "Native screen", color: color, over: window)
            #else
            guard let presenter = context.viewController else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let cover = context.coverApp()
            defer { cover.release() }
            await NativeDemoScreen.show(title: params.title ?? "Native screen", color: color, over: presenter)
            #endif
            return Closed(seconds: Date().timeIntervalSince(started))
        }

        context.addHandler("pickFile") { (_: Empty) async throws -> Picked? in
            #if os(tvOS)
            throw HaylenFailure("Apple TV has no file picker.", code: "unsupported")
            #elseif os(macOS)
            guard let window = context.window else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let cover = context.coverApp()
            defer { cover.release() }
            return await NativeDemoPicker.pick(over: window).map { Picked(name: $0) }
            #else
            guard let presenter = context.viewController else {
                throw HaylenFailure("The app has no window yet.", code: "noWindow")
            }
            let cover = context.coverApp()
            defer { cover.release() }
            return await NativeDemoPicker.pick(over: presenter).map { Picked(name: $0) }
            #endif
        }

        // The confirm screen of the plugin: a UIKit controller over the app on iOS, iPadOS, Mac Catalyst and tvOS, and an AppKit sheet of the window of the app on macOS. The engine covers the app before the screen shows and until it ends, and the runtime ends the screen with the code `cancelled` when the person closes it without an answer.
        context.addScreen("confirm") { (params: Confirm, screen: HaylenScreen) in
            #if os(macOS)
            let via = "an AppKit sheet"
            #else
            let via = "UIKit"
            #endif
            let controller = NativeDemoConfirm(title: params.title, question: params.question) { confirmed in
                screen.finish(encoding: Confirmed(confirmed: confirmed, via: via, language: Self.language))
            }
            #if os(macOS)
            screen.presentSheet(controller)
            #else
            screen.present(controller)
            #endif
        }

        // The same question in SwiftUI through a hosting controller, presented over the app on iOS, iPadOS and tvOS and in a window of its own on Mac Catalyst and macOS. The dismiss action of SwiftUI does nothing in the root of a window of Mac Catalyst, so Close ends the screen as `cancelled` itself, which closes what shows it on every platform.
        context.addScreen("swiftUI") { (params: Confirm, screen: HaylenScreen) in
            #if os(macOS) || targetEnvironment(macCatalyst)
            let via = "a SwiftUI window"
            #else
            let via = "SwiftUI"
            #endif
            let view = NativeDemoConfirmView(title: params.title, question: params.question) { confirmed in
                screen.finish(encoding: Confirmed(confirmed: confirmed, via: via, language: Self.language))
            } closed: {
                screen.fail("The person closed the screen.", code: "cancelled", data: nil)
            }
            #if os(macOS)
            let hosting = NSHostingController(rootView: view)
            hosting.title = params.title
            screen.presentWindow(hosting)
            #elseif targetEnvironment(macCatalyst)
            // The window opens with the title and at the size that the controller prefers.
            let hosting = UIHostingController(rootView: view)
            hosting.title = params.title
            hosting.preferredContentSize = CGSize(width: 560, height: 320)
            screen.presentWindow(hosting)
            #else
            screen.present(UIHostingController(rootView: view))
            #endif
        }
    }

    // The notifications ask the person through the notification center, which shows its prompt the first time. The notification center of a process without a bundle, such as a player run from a terminal, raises an exception, so the plugin leaves it alone there.
    private func registerNotifications(_ context: HaylenPluginContext) {
        if Bundle.main.bundleIdentifier != nil {
            UNUserNotificationCenter.current().delegate = self
        }

        // The notification comes after the seconds pass, whether the app runs, waits in the background or was closed.
        context.addHandler("notify") { [unowned self] (params: Notify) async throws -> Scheduled in
            #if os(tvOS)
            throw HaylenFailure("Apple TV shows no notifications.", code: "unsupported")
            #else
            try await self.access.requireNotifications()
            let content = UNMutableNotificationContent()
            content.title = params.title
            content.body = params.body
            content.sound = .default
            let identifier = Self.notificationPrefix + UUID().uuidString
            let trigger = UNTimeIntervalNotificationTrigger(timeInterval: max(params.seconds, 1), repeats: false)
            try await UNUserNotificationCenter.current().add(UNNotificationRequest(identifier: identifier, content: content, trigger: trigger))
            return Scheduled(identifier: identifier, seconds: params.seconds, language: Self.language)
            #endif
        }
    }

    // The plugin needs the usage description of the contacts, which its `plugin.json` leaves out of the `Info.plist` on purpose, so the call shows how a requirement that the project of the app lacks fails with the code `unsupported` and lists what is missing in `data.missing`. An app whose `Info.plist` has the description gets the answer.
    private func registerRequirements(_ context: HaylenPluginContext) {
        context.addHandler("requirementCheck") { (_: Empty) async throws -> Met in
            try context.require(.usageDescription("NSContactsUsageDescription"))
            return Met(met: true, language: Self.language)
        }
    }

    // The plugin depends on the plugin `native-base`, whose Swift sources compile into the same app target, so this plugin calls `NativeBase` directly.
    private func registerDependency(_ context: HaylenPluginContext) {
        context.addHandler("dependency") { (params: Dependency) async throws -> Described in
            Described(text: NativeBase.describe(params.text), language: Self.language)
        }
    }

    // A notification of the plugin shows while the app is in front too. The notification center may call its delegate on any queue.
    nonisolated func userNotificationCenter(_ center: UNUserNotificationCenter, willPresent notification: UNNotification, withCompletionHandler completionHandler: @escaping (UNNotificationPresentationOptions) -> Void) {
        #if os(tvOS)
        completionHandler([])
        #else
        completionHandler(notification.request.identifier.hasPrefix(Self.notificationPrefix) ? [.banner, .list, .sound] : [])
        #endif
    }

    #if !os(tvOS)
    // The tap on a notification of the plugin reaches the app as `notificationOpened`, retained, so the tap that launched the app waits for the first listener.
    nonisolated func userNotificationCenter(_ center: UNUserNotificationCenter, didReceive response: UNNotificationResponse, withCompletionHandler completionHandler: @escaping () -> Void) {
        let request = response.notification.request
        if request.identifier.hasPrefix(Self.notificationPrefix) {
            let identifier = request.identifier
            let title = request.content.title
            let action = response.actionIdentifier == UNNotificationDefaultActionIdentifier ? "open" : response.actionIdentifier
            Task { @MainActor in
                self.context.emit("notificationOpened", payload: ["identifier": identifier, "title": title, "action": action, "language": Self.language], options: .retain)
            }
        }
        completionHandler()
    }
    #endif

    #if !os(macOS)
    func application(_ application: UIApplication, didFinishLaunchingWithOptions launchOptions: [UIApplication.LaunchOptionsKey: Any]? = nil) {
        if ProcessInfo.processInfo.arguments.contains("--hold-engine") {
            engineHold = context.holdEngine("demoLaunch")
        }

        // The simulator refuses the requests of BGTaskScheduler, so the launch argument starts the task the way the launch handler of a task does once the system wakes the app, and the app hears how it finished as a retained event.
        if ProcessInfo.processInfo.arguments.contains("--background-task") {
            let context = context!
            backgroundTask = context.startBackgroundTask("demoRefresh", seconds: 25) { succeeded in
                context.emit("backgroundTaskFinished", payload: ["name": "demoRefresh", "succeeded": succeeded], options: .retain)
            }
        }
    }
    #endif

    #if os(macOS)
    func application(_ application: NSApplication, open urls: [URL]) {
        for url in urls {
            context.emit("urlOpened", payload: ["url": url.absoluteString], options: .retain)
        }
    }
    #else
    #if os(iOS) && !targetEnvironment(macCatalyst)
    func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options connectionOptions: UIScene.ConnectionOptions) {
        readerBar = (scene as? UIWindowScene).flatMap(NativeDemoReaderBar.init(scene:))
    }
    #endif

    // The runtime hands the links that launch the app here too, right after the scene connects, and the retained event waits for the first listener.
    func scene(_ scene: UIScene, openURLContexts URLContexts: Set<UIOpenURLContext>) {
        for opened in URLContexts {
            context.emit("urlOpened", payload: ["url": opened.url.absoluteString], options: .retain)
        }
    }
    #endif

    // The colors of a frame of the camera that the demo simulates, which move with the index of the frame, the same on every platform.
    private static func fillFrame(_ pixels: UnsafeMutablePointer<UInt8>, width: Int, height: Int, index: Int) {
        for y in 0..<height {
            for x in 0..<width {
                let pixel = pixels + (y * width + x) * 4
                pixel[0] = UInt8(truncatingIfNeeded: x * 255 / width + index * 3)
                pixel[1] = UInt8(truncatingIfNeeded: y * 255 / height + index * 2)
                pixel[2] = UInt8(truncatingIfNeeded: (x + y + index * 4) / 2)
                pixel[3] = 255
            }
        }
    }

    private static var platform: String {
        #if os(macOS)
        return "macos"
        #elseif targetEnvironment(macCatalyst)
        return "catalyst"
        #elseif os(tvOS)
        return "tvos"
        #elseif os(visionOS)
        return "visionos"
        #else
        return "ios"
        #endif
    }

    // The parameter `bannerColor` as a color, which is `#RRGGBB`.
    private static func color(of context: HaylenPluginContext) throws -> CGColor {
        let text = context.parameters["bannerColor"] as? String ?? ""
        guard text.count == 7, text.hasPrefix("#"), let value = UInt32(text.dropFirst(), radix: 16) else {
            throw HaylenFailure("The parameter \"bannerColor\" must be a color as \"#RRGGBB\", not \"\(text)\".", code: "invalidColor")
        }
        return CGColor(srgbRed: CGFloat((value >> 16) & 0xFF) / 255, green: CGFloat((value >> 8) & 0xFF) / 255, blue: CGFloat(value & 0xFF) / 255, alpha: 1)
    }

    // Draws the picture of the demo with CoreGraphics and encodes it as a PNG file with ImageIO.
    private static func drawPicture(width: Int, height: Int) -> Data? {
        let space = CGColorSpace(name: CGColorSpace.sRGB)!
        guard let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0, space: space, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
            return nil
        }
        NativeDemoScene.draw(in: context, width: CGFloat(width), height: CGFloat(height), seconds: 0)
        guard let image = context.makeImage() else {
            return nil
        }
        let png = NSMutableData()
        guard let destination = CGImageDestinationCreateWithData(png as CFMutableData, "public.png" as CFString, 1, nil) else {
            return nil
        }
        CGImageDestinationAddImage(destination, image, nil)
        return CGImageDestinationFinalize(destination) ? png as Data : nil
    }

    private nonisolated static func countPrimes(below limit: Int) -> Int {
        guard limit > 2 else {
            return 0
        }
        var composite = [Bool](repeating: false, count: limit)
        var count = 0
        for number in 2..<limit where !composite[number] {
            count += 1
            var multiple = number * number
            while multiple < limit {
                composite[multiple] = true
                multiple += number
            }
        }
        return count
    }
}
