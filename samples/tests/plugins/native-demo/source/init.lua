-- Lua API of the Native Demo plugin, which an app loads with `require('native-demo')`. Swift on Apple platforms, Kotlin on Android, JavaScript on the web and the desktop half of its engine part on the desktops answer its calls and send its events, with the APIs of each platform alone.
local haylen = require('haylen')
local audio = require('haylen.audio')
local bridge = require('haylen.bridge')

local handle = bridge.plugin('native-demo')
local demo = {}

-- Every app that loads the module tells the native part that it started, which then sends `lastError` when the app before it in the process stopped with an error.
if handle.native then
    handle:send('start')
end

demo.id = handle.id
demo.version = handle.version

-- Calls a method whose native part uses a capability that the system gates, the camera, the microphone, the location or notifications, and returns its answer, or `nil`, the message and the failure `{code, message, data}`, so it runs inside a task. Android gates them behind permissions of the manifest, which the plugin asks the person for through its screen `<capability>Permission` first: an Activity Result contract that shows the permission dialog of the system under the stable key `haylen.native-demo.<capability>Permission`, and that Android answers at once where the app holds the permissions already. Apple platforms and the web need no screen, since the native part asks the system itself, through the API of the capability, before it uses it. A refusal fails with the code `denied`.
function demo.callWithAccess(capability, method, params)
    if haylen.platform == 'android' then
        local _, message, failure = handle:openScreenAsync(capability .. 'Permission', nil, {opaque = false}):await()
        if failure then
            return nil, message, failure
        end
    end
    return handle:callAsync(method, params):await()
end

-- Whether the native part of the plugin runs on this platform. Every other function needs it, and calls without it fail with the code `noHandler`.
function demo.available()
    return handle.native
end

-- The parameters of the plugin: the values of `haylen.json` over the defaults of `plugin.json`.
function demo.parameters()
    return handle.parameters
end

-- Sends any JSON value to the native part, which answers with `{echo, thread, language}`, where `thread` names the thread that answered.
function demo.echoAsync(value)
    return handle:callAsync('echo', {value = value})
end

-- Asks the engine part of the plugin, which answers on every platform before any native part of the platform with `{part, language, engine}`, where `engine` is the number of the engine of the app among the engines that started in the process, which the process part of the plugin counts.
function demo.engineInfoAsync()
    return handle:callAsync('engineInfo')
end

-- Asks the engine part for the window of the app as the engine hands it to native code, and answers `{system, handles, frameOnMain}`: the window system, the names of the native handles that the part received and whether the frames run on the main thread of the system.
function demo.windowHandlesAsync()
    return handle:callAsync('windowHandles')
end

-- Asks the engine part to add its runtime of XR "nativeDemo", which runs sessions of augmented reality in a room that it makes up, before every other runtime, and answers `{runtime, language}`. The runtime stays until `removeArRuntimeAsync` or until the app stops.
function demo.addArRuntimeAsync()
    return handle:callAsync('addArRuntime')
end

-- Asks the engine part to remove its runtime of XR, which ends the sessions it runs, and answers `nil`.
function demo.removeArRuntimeAsync()
    return handle:callAsync('removeArRuntime')
end

-- Sends the bytes of a string to the native part as a byte buffer, and the native part answers with `{data, size, thread, language}`, where `data` holds the same bytes.
function demo.echoBytesAsync(data)
    return handle:callAsync('echoBytes', {data = bridge.bytes(data)})
end

-- Draws an image of `width` by `height` pixels natively and answers with `{png, width, height, drawnWith, language}`, where `png` holds the bytes of a PNG file.
function demo.generatedImageAsync(width, height)
    return handle:callAsync('generatedImage', {width = width, height = height})
end

-- Fills a frame of `width` by `height` RGBA pixels natively, as a camera would, and answers with `{frame, width, height, index, language}`, where `frame` is a data view whose memory the native part and the app share without a copy.
function demo.captureFrameAsync(width, height)
    return handle:callAsync('captureFrame', {width = width, height = height})
end

-- Hands a data view to the native part, which reads its bytes in place, writes the text of `mark` into its first bytes and answers with `{checksum, size, mark, language}`.
function demo.checksumViewAsync(view)
    return handle:callAsync('checksumView', {view = view})
end

-- Counts the primes below `limit` on a background thread and answers with `{primes, thread, detail, language}`.
function demo.computeAsync(limit)
    return handle:callAsync('compute', {limit = limit})
end

-- Always fails with the code `demoFailure` and the data `{reason, language}`.
function demo.failAsync()
    return handle:callAsync('fail')
end

-- Never answers by itself. When the app cancels the call or its timeout passes, the native part hears it and sends `waitCancelled` with the token.
function demo.waitAsync(token, options)
    return handle:callAsync('wait', {token = token}, options)
end

function demo.onWaitCancelled(listener)
    return handle:on('waitCancelled', listener)
end

-- Calls `listener` with `{name, succeeded}` once the system heard how the app finished the background task that the plugin started, retained so the app that starts after the task hears it. The options take the `owner` of the listener.
function demo.onBackgroundTaskFinished(listener, options)
    return handle:on('backgroundTaskFinished', listener, options)
end

-- Starts or stops the native timer that sends `tick` every `tickInterval` seconds, and answers with `{enabled, interval}`. The Lua API passes the interval, since the desktop part receives no parameters.
function demo.setTickingAsync(enabled)
    return handle:callAsync('ticks', {enabled = enabled, interval = handle.parameters.tickInterval})
end

-- Calls `listener` with `{count, thread, language}` for every tick of the native timer.
function demo.onTick(listener)
    return handle:on('tick', listener)
end

-- Sends `count` batched events of the name `burst` 30 times per second for `ticks` ticks, and then `burstDone` with `{events, ticks, language}`. The events of one frame reach the listener of `onBurst` as one list of `{tick, index, language}`.
function demo.burstAsync(count, ticks)
    return handle:callAsync('burst', {count = count, ticks = ticks})
end

function demo.onBurst(listener)
    return handle:on('burst', listener)
end

function demo.onBurstDone(listener)
    return handle:on('burstDone', listener)
end

-- Hands the service of the plugin, which holds the engine while a client binds it on Android, the report of what the app does without an activity, a table that the client reads as JSON.
function demo.engineReportAsync(report)
    return handle:callAsync('engineReport', report)
end

-- Starts the picture of the island with its waves moving, which the native part draws 30 times per second into the video stream `island`, and answers with `{width, height, fps, format, thread, buffers, language}`, where `buffers` names the kind of the buffers of the GPU that it draws into, `pixelBuffer`, `hardwareBuffer`, `videoFrame`, `sharedHandle` or `dmaBuf`, or says why it hands over pixels.
function demo.startVideoAsync()
    return handle:callAsync('startVideo')
end

function demo.stopVideoAsync()
    return handle:callAsync('stopVideo')
end

-- The video stream of the island, or `nil` until the native part opened it.
function demo.videoStream()
    return handle:videoStream('island')
end

-- Connects the virtual controller of GameController with a left stick and the south button, which the plugin draws over the app and the app reads as one more gamepad, and answers with `{name, elements, language, gameControllerAlone}`, the last telling whether the view of the app hands the buttons of controllers to GameController alone. Only iPhones and iPads with iOS 17 or later have it, and the others fail with the code `unsupported`.
function demo.showVirtualControllerAsync()
    return handle:callAsync('showVirtualController')
end

function demo.hideVirtualControllerAsync()
    return handle:callAsync('hideVirtualController')
end

-- Starts a sine wave of the frequency in hertz that the native part synthesizes into the audio stream `tone`, and answers with `{frequency, sampleRate, channels, format, language}`.
function demo.startToneAsync(frequency)
    return handle:callAsync('startTone', {frequency = frequency})
end

function demo.stopToneAsync()
    return handle:callAsync('stopTone')
end

-- The audio stream of the tone, or `nil` until the native part opened it.
function demo.audioStream()
    return handle:audioStream('tone')
end

-- The native part sends `loaded` retained once it loads, so the first listener receives `{language, platform}` however late it connects.
function demo.onLoaded(listener)
    return handle:on('loaded', listener)
end

-- Answers with the parameters as the native part received them from the platform.
function demo.nativeParametersAsync()
    return handle:callAsync('parameters')
end

-- Shows the native banner, or places it again, at the anchor `'top'` or `'bottom'`, reserving its edge of the screen when `reserve` is `true`. Answers with `{anchor, reserve, visible}`.
function demo.showBannerAsync(anchor, reserve)
    return handle:callAsync('showBanner', {anchor = anchor, reserve = reserve})
end

function demo.setBannerVisibleAsync(visible)
    return handle:callAsync('setBannerVisible', {visible = visible})
end

function demo.removeBannerAsync()
    return handle:callAsync('removeBanner')
end

-- Calls `listener` with `{count}` whenever the native button of the banner is tapped.
function demo.onBannerTapped(listener)
    return handle:on('bannerTapped', listener)
end

-- Shows a native screen over the whole app, which covers it until the Close button closes the screen. Answers with `{seconds}` once it closed.
function demo.showScreenAsync(title)
    return handle:callAsync('showScreen', {title = title})
end

-- Opens the confirm screen of the plugin, which covers the app while it shows: a UIKit controller on iOS, iPadOS, Mac Catalyst and tvOS, a sheet on macOS, an AndroidX activity of its own on Android, a popup page on the web and a native window over the window of the app on the desktops. Answers with `{confirmed, via, language}` once the person answers, and fails with the code `cancelled` when the person closes the screen. The table `options` takes the `state` that comes back with a restored end, `opaque`, `owner`, `cancel` and `timeout`, like `handle:openScreenAsync`.
function demo.openScreenAsync(options)
    return handle:openScreenAsync('confirm', {title = 'Native Demo', question = 'Does the app get an answer?'}, options)
end

-- Opens the same question in SwiftUI, which only Apple platforms have: over the app on iOS, iPadOS and tvOS and in a window of its own on Mac Catalyst and macOS. It answers like `demo.openScreenAsync`, and its Close button fails the call with the code `cancelled`.
function demo.openSwiftUIScreenAsync(options)
    return handle:openScreenAsync('swiftUI', {title = 'SwiftUI', question = 'Does the SwiftUI screen answer the app?'}, options)
end

-- Opens the confirm screen of the web by leaving the page for a page of the plugin, which comes back with the answer in its address. The page loads again, so the answer reaches the new app as `screenRestored` with the state.
function demo.openRedirectScreenAsync(options)
    return handle:openScreenAsync('redirect', {title = 'Native Demo', question = 'Does the app get an answer after the page loads again?'}, options)
end

-- Calls `listener` with `{screen, state, result}` or `{screen, state, error}` of a screen whose app restarted, or whose page loaded again, before it ended. The event is retained, so the first listener receives it however late it connects.
function demo.onScreenRestored(listener)
    return handle:on('screenRestored', listener)
end

-- Lets the person pick a file with the file picker of the platform and answers with `{name}`, or `nil` when the picker was cancelled.
function demo.pickFileAsync()
    return handle:callAsync('pickFile')
end

-- Schedules a local notification of the plugin after `seconds`, once the person allowed notifications, and returns `{identifier, seconds, language}` inside a task, or `nil`, the message and the failure.
function demo.notify(seconds)
    return demo.callWithAccess('notifications', 'notify', {seconds = seconds, title = 'Native Demo', body = 'Tap to open Haylen Tests.'})
end

-- Calls `listener` with `{identifier, title, action, language}` when the person taps a notification of the plugin. The native part sends `notificationOpened` retained, so the tap that launched the app reaches the first listener.
function demo.onNotificationOpened(listener)
    return handle:on('notificationOpened', listener)
end

-- Calls the native part of this plugin, which calls the helper of the plugin `native-base` that it depends on directly, in Swift, Kotlin or JavaScript, and answers with `{text, language}`, where `text` is what the helper wrote.
function demo.dependencyAsync(text)
    return handle:callAsync('dependency', {text = text})
end

-- Calls a method whose native part needs something that the plugin leaves out of the project of the app on purpose, such as the permission `android.permission.READ_CONTACTS` on Android. It fails with the code `unsupported` and lists each missing requirement in `data.missing` as `{kind, name, file, snippet}`, and answers with `{met, language}` in an app whose project adds it.
function demo.requirementCheckAsync()
    return handle:callAsync('requirementCheck')
end

-- Calls `listener` with `{url}` for every URL that opens the app. The native part sends `urlOpened` retained, so the URL that launched the app reaches the first listener.
function demo.onUrlOpened(listener)
    return handle:on('urlOpened', listener)
end

-- Calls `listener` with `{message, file, line, language}` of the error that stopped the previous app of the process, which the native part sends retained when the next app starts.
function demo.onLastError(listener)
    return handle:on('lastError', listener)
end

-- The simulations below stand in for the SDKs that real plugins bring, such as cameras, maps, stores, ads and sign-in, with the APIs of each platform alone. Each one answers with what the platform gives, and fails with the code `unsupported` and the reason where the platform cannot run it. A purchase, an ad and a sign-in take over the app until they end, so they are screens of the plugin, which the engine covers the app for, and the table `options` of each takes the `state`, `opaque`, `owner`, `cancel` and `timeout` of `handle:openScreenAsync`.

-- Starts the camera, once the person allowed it, whose frames the native part pushes into the video stream `camera`, and returns `{width, height, facing, language}` inside a task, or `nil`, the message and the failure. The argument `facing`, `'front'` or `'back'`, asks for the camera that faces that way, and a device without one fails with the code `unsupported`, while without it the default camera of the system starts. The answer tells the way that the system says the camera faces, `'front'`, `'back'` or `'unspecified'`.
function demo.startCamera(facing)
    if facing ~= nil and facing ~= 'front' and facing ~= 'back' then
        error(string.format('The facing of a camera is "front" or "back", or nil for the default camera, and not "%s".', tostring(facing)), 2)
    end
    return demo.callWithAccess('camera', 'startCamera', {facing = facing})
end

function demo.stopCameraAsync()
    return handle:callAsync('stopCamera')
end

-- The video stream of the camera, or `nil` until the native part opened it.
function demo.cameraStream()
    return handle:videoStream('camera')
end

-- Takes a photo from the camera that runs and answers with `{jpeg, width, height, language}`, where `jpeg` holds the bytes of a JPEG file.
function demo.takePhotoAsync()
    return handle:callAsync('takePhoto')
end

-- Starts the microphone, once the person allowed it, whose samples the native part pushes into the audio stream `microphone`, and returns `{sampleRate, channels, language}` inside a task, or `nil`, the message and the failure. The native part sends `microphoneLevel` with `{level, language}`, the level from 0 to 1, about ten times per second.
function demo.startMicrophone()
    local recording = audio.addSessionRequest({category = 'playback', mixWithOthers = true, record = true})
    local started, message, failure = demo.callWithAccess('microphone', 'startMicrophone')
    if failure then
        recording:disconnect()
        return nil, message, failure
    end

    demo.endRecording()
    demo.recording = recording
    return started
end

function demo.stopMicrophoneAsync()
    demo.endRecording()
    return handle:callAsync('stopMicrophone')
end

-- Ends the request that keeps the audio session recording while the microphone runs.
function demo.endRecording()
    if demo.recording then
        demo.recording:disconnect()
        demo.recording = nil
    end
end

-- The audio stream of the microphone, or `nil` until the native part opened it.
function demo.microphoneStream()
    return handle:audioStream('microphone')
end

function demo.onMicrophoneLevel(listener)
    return handle:on('microphoneLevel', listener)
end

-- Asks the platform where the device is, once the person allowed the location, and returns `{latitude, longitude, accuracy, language}` inside a task, the accuracy in meters, or `nil`, the message and the failure.
function demo.location()
    return demo.callWithAccess('location', 'location')
end

-- Shows a native map at the anchor `'top'` or `'bottom'` over the app, centered on the latitude and the longitude, and answers with `{anchor, latitude, longitude, drawnWith, language}`. Apple platforms show MapKit, and the other platforms draw a map of their own, as the view of a map SDK would.
function demo.showMapAsync(anchor, latitude, longitude)
    return handle:callAsync('showMap', {anchor = anchor, latitude = latitude, longitude = longitude})
end

function demo.removeMapAsync()
    return handle:callAsync('removeMap')
end

-- Opens the share sheet of the platform with the text and the url, which may be `nil`, and answers with `{shared, language}`, where `shared` tells whether the person shared, or is `nil` where the platform does not tell.
function demo.shareAsync(text, url)
    return handle:callAsync('share', {text = text, url = url})
end

-- Opens another app: `'settings'` the settings of this app, `'maps'` a map app at a place and `'mail'` a new message. Answers with `{opened, language}`.
function demo.openAppAsync(kind)
    return handle:callAsync('openApp', {kind = kind})
end

-- Answers with the list of the products of the fake store, each `{id, title, description, price, currency, kind}`, where `kind` is `'consumable'` or `'nonConsumable'`.
function demo.productsAsync()
    return handle:callAsync('products')
end

-- Opens the purchase sheet of a product and answers with `{productId, transactionId, receipt, language}` once the person buys it, and fails with the code `cancelled` when the person declines. Nothing is charged.
function demo.purchaseAsync(productId, options)
    return handle:openScreenAsync('purchase', {productId = productId}, options)
end

-- Answers with the products that the device bought and keeps, each `{productId, transactionId}`, and sends `purchaseUpdated` for each one as restored.
function demo.restorePurchasesAsync()
    return handle:callAsync('restorePurchases')
end

-- Calls `listener` with `{productId, transactionId, state, language}` whenever a purchase is made or restored, where `state` is `'purchased'` or `'restored'`.
function demo.onPurchaseUpdated(listener)
    return handle:on('purchaseUpdated', listener)
end

-- Shows a fake full-screen ad until the person continues to the app, and answers with `{closed, language}`.
function demo.showInterstitialAsync(options)
    return handle:openScreenAsync('interstitial', {placement = 'demo'}, options)
end

-- Shows a fake rewarded ad and answers with `{rewarded, amount, currency, language}`, where `rewarded` tells whether the person watched it to the end, which also sends `adRewarded`.
function demo.showRewardedAsync(options)
    return handle:openScreenAsync('rewarded', {placement = 'demo'}, options)
end

-- Calls `listener` with `{amount, currency, language}` when a rewarded ad grants its reward.
function demo.onAdRewarded(listener)
    return handle:on('adRewarded', listener)
end

-- Opens the fake sign-in, where the person picks an account, and answers with `{userId, name, email, token, language}`, or fails with the code `cancelled`.
function demo.signInAsync(options)
    return handle:openScreenAsync('signIn', {scopes = {'profile', 'email'}}, options)
end

function demo.signOutAsync()
    return handle:callAsync('signOut')
end

-- Answers with the account that signed in, or `nil`.
function demo.currentUserAsync()
    return handle:callAsync('currentUser')
end

-- Calls `listener` with the account whenever a person signs in, and with `nil` when the person signs out.
function demo.onUserChanged(listener)
    return handle:on('userChanged', listener)
end

return demo
