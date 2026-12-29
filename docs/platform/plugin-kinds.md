# 🧭 Kinds of plugins

This guide lists every kind of plugin that people make for Haylen, from ads to language runtimes. For each kind it names the mechanisms that the plugin uses, the contributions that it brings to the project of each platform, the rules of the stores that it follows and the limits of the platforms that no plugin can cross. It is a map: each kind links to the guides that explain its mechanisms, and [Plugins](plugins.md) explains how a plugin is made.

## The mechanisms

Every plugin is built from the same few pieces, and each kind below uses some of them.

| Mechanism | What it gives a plugin | Guide |
| --- | --- | --- |
| Lua API | The module that `require('<id>')` loads, the same on every platform. | [The Lua API of a plugin](plugins.md#the-lua-api-of-a-plugin) |
| Native parts | Swift or Objective-C on Apple platforms, Kotlin or Java on Android and an ES module on the web, which answer the calls and send the events of the bridge. | [The Apple part](plugins.md#the-apple-part), [The Android part](plugins.md#the-android-part), [The web part](plugins.md#the-web-part) |
| Engine part | A plugin of the plugin contract in C or C++, which joins the plugin set of every engine, adds services and entries to registries and answers the bridge on the desktops. | [Engine parts](plugins.md#engine-parts) |
| Native libraries | Plain C libraries that Lua calls through `ffi`. | [Native code](native.md) |
| Contributions | What the project of each platform declares for the plugin, such as keys of the `Info.plist`, entries of the Android manifest, frameworks and app extensions. | [Contributions](../reference/plugin-json.md#contributions) |
| Permissions | The permissions that the plugin owns and asks the system for. | [Permissions](plugins.md#permissions) |
| Screens and native views | Native screens that cover the app and native views that sit in the layout of a GUI. | [Plugin screens](plugins.md#plugin-screens), [Native views](plugins.md#native-views) |
| Tool extensions | Programs that the command `haylen` runs while it prepares, builds, packages and publishes an app. | [Tool extensions](../tools/extensions.md) |
| Editor modules | An ES module that a web editor starts to add inspectors, property editors, gizmos, panels and commands for the types of the plugin. | [Extending the editor](../tools/build.md#extending-the-editor) |
| Language runtimes | The runtime of another language, which runs the apps of its kind. | [Language runtimes](../core/languages.md) |

A plugin declares its parts and contributions in `plugin.json`. This one is an ad plugin with a native part on Android and on Apple platforms, its permission, the keys that the `Info.plist` needs, the package of its SDK and the id of the app that the manifest of its Android module reads.

```json
{
    "contract": 175,
    "id": "ads",
    "name": "Ads",
    "version": "1.0.0",
    "description": "Shows banner, interstitial and rewarded ads.",
    "platforms": ["ios", "android"],
    "parts": {
        "lua": {},
        "apple": {"class": "AdsPlugin", "sources": "apple"},
        "android": {"module": "android", "class": "com.example.ads.AdsPlugin"}
    },
    "permissions": ["tracking"],
    "parameters": {
        "iosAppId": {"type": "string", "description": "The id of the app in the console of the ad network.", "platforms": ["ios"], "required": true},
        "androidAppId": {"type": "string", "description": "The id of the app in the console of the ad network.", "platforms": ["android"], "required": true}
    },
    "contributions": [
        {"type": "apple.infoPlist", "values": {"NSUserTrackingUsageDescription": "Your data is used to show ads that fit you.", "AdNetworkAppId": "${iosAppId}"}},
        {"type": "apple.swiftPackage", "name": "AdsSDK", "url": "https://example.com/ads-sdk.git", "exactVersion": "4.2.0", "products": ["AdsSDK"]},
        {"type": "android.mavenRepository", "url": "https://maven.example.com/releases"},
        {"type": "android.manifestPlaceholder", "name": "adsAppId", "value": "${androidAppId}"}
    ]
}
```

## Kinds that bring an SDK

These plugins wrap the SDK of a service in the native part of each platform and give the app one Lua API.

### Ads

An ad plugin shows banners as native views in the layout of a GUI and interstitial and rewarded ads as screens that cover the app. It pauses the sound of the app while an ad plays, through the covers of the engine, and owns the tracking permission where a platform has one. On iOS, iPadOS, tvOS and visionOS, an app asks the person through App Tracking Transparency before it tracks them, with the `NSUserTrackingUsageDescription` that an `apple.infoPlist` contribution declares, and the SDK lists its ad networks in the `SKAdNetworkItems` of the `Info.plist` and its data in the privacy manifest through `apple.privacy`. On Android, an app that targets Android 13 or later reads the advertising ID only with the permission `com.google.android.gms.permission.AD_ID`, which the manifest of its module declares, and Google Play asks for the use of the ID in the Data safety form. An ad plugin brings no web part where the network has no web SDK, so its `platforms` leave the web out.

### Analytics and crash reports

An analytics plugin sends the events that the app names, and a crash report plugin hears the errors of the app through the event `appErrorRaised` and the native crashes through the service `haylen.platform.CrashReports`. A crash plugin uploads the symbols of a Release build, the dSYMs, the debug files and the source maps that every Release build keeps in `symbols/`, through a tool extension of the kind `symbolProcessor`. Both declare what they collect: in the privacy manifest through `apple.privacy` and the privacy labels of the App Store, and in the Data safety form of Google Play.

### Purchases and subscriptions

A purchase plugin sells the digital goods and subscriptions of an app through the payment system of the store, StoreKit on Apple platforms and Google Play Billing on Android, which both stores require for digital goods, apart from the exceptions that the rules of each store list for some countries and kinds of apps. Its native part finishes the transactions that arrive while the app is closed, so it sends them as retained events, which reach the app once it listens. The web has no store, so the web part of a purchase plugin talks to a payment service of the web, or the plugin leaves the web out.

### Sign-in and accounts

A sign-in plugin runs the flow of a provider of accounts in a screen of the system, such as `ASAuthorizationController` on Apple platforms and Credential Manager on Android, and hands the app a token. The App Store requires an app that signs people in with a service of another company to offer an equivalent option that limits the data it collects, which Sign in with Apple meets, and that option needs the capability `com.apple.developer.applesignin`, which an `apple.entitlements` contribution declares.

### Game services

A plugin of game services brings achievements, leaderboards, the saves of each player and their sign-in, Game Center on Apple platforms and Play Games Services on Android. Game Center needs the capability `com.apple.developer.game-center`.

### Notifications

A notification plugin posts local notifications and receives push messages. On Apple platforms it links UserNotifications, becomes the delegate of the notification center while the app launches and declares `aps-environment` through `apple.entitlements` for push messages. It names what it owns, `notificationCenter` and `pushNotifications`, in [`systemRole`](../reference/plugin-json.md#roles-of-the-system) contributions, so no other plugin of the app replaces it. On Android 13 and later it owns the permission `POST_NOTIFICATIONS`, and its taps open the app through the link activity of `haylen-links`. On the web it needs the service worker of the site, which a `web.serviceWorker` contribution joins, and Safari on iOS and iPadOS shows push messages only for a site that the person added to the home screen. The native side of a notification plugin is in [Notifications](plugins.md#notifications).

## Kinds that reach the device

These plugins use the APIs of each system without an SDK of another company, so most of them run on every platform.

### Capabilities behind a permission

The camera, the microphone, the location, Bluetooth, contacts, the photo library, health data and motion sensors each live in a plugin that owns its permission, checks its requirements and asks the system before it uses the capability, as [Permissions](plugins.md#permissions) explains. Each one declares the usage description of its permission through `apple.infoPlist`, such as `NSCameraUsageDescription`, and the permission in the manifest of its module, and a browser asks the person only after a gesture, which the `userActivation` of the web part names. A plugin that hands the app frames of the camera or samples of the microphone sends them through the streams of the plugin, which keep the newest video frame and a ring of samples, so no frame crosses the bridge as JSON.

### Maps, web views and other native views

A plugin that shows a native view, such as a map or a web page, places it in the layout of a GUI through the service `haylen.platform.NativeViews`, so the view moves, clips and hides with its node, or by a rectangle of the window outside any GUI. tvOS offers no web view to apps, so a web view plugin leaves `tvos` out of its `platforms`. A native view sits above or below everything that the engine draws, never between two layers of it, and the engine never draws its pixels.

### Video players and protected video

The video of the engine decodes with the decoders of each platform through `haylen.platform.SystemVideoDecoders`, or with the decoders that plugins add to `haylen.graphics.VideoDecoders`, and draws each frame as a texture. Protected video, which FairPlay, Widevine or PlayReady decrypts, never becomes a texture: the system decodes it into memory that no app reads, so a plugin of protected video shows it in a native view, such as an `AVPlayerLayer` on Apple platforms, a secure `SurfaceView` on Android and a `video` element on the web, and the app draws its controls around that view.

### Media controls and background audio

A plugin that shows what plays in the controls of the system, the lock screen and the controls of headphones and cars uses MPNowPlayingInfoCenter and MPRemoteCommandCenter on Apple platforms and a media session with its service on Android. It brings the declaration that the system reads to let the app play in the background, the mode `audio` of `UIBackgroundModes` through `apple.infoPlist` and a service of the type `mediaPlayback` through `android.manifest`, and the engine reads that declaration while the app runs, as [Playing in the background](../audio/audio.md#playing-in-the-background) explains.

### Links, sharing and pickers

A plugin of links declares the scheme of its links through a `urlScheme` contribution, which every backend registers, and the links of its domain through `applinks:` in `apple.entitlements` and the files of `.well-known` of the site through `web.wellKnownFile`. A share plugin opens the share sheet of the system, and a picker plugin opens the pickers of files, photos and contacts, whose files the app reads through a file system that the plugin mounts by its scheme in `haylen.io.FileSystems`, such as `content://`. A browser opens a share sheet and a picker only after a gesture, so the web part lists those methods in `userActivation`.

### Vibration, haptics and dialogs

A haptics plugin plays the patterns of the device, and a dialog plugin shows the native alerts, date pickers and menus of the system. The vibration of gamepads belongs to the engine, so a haptics plugin covers only the device itself.

### Car displays

A car plugin adds the display of the car to `haylen.platform.Displays`, so the app opens an output on it and its input arrives tagged with the id of that display. CarPlay shows the apps of a few categories, such as audio, navigation and communication, and the app needs the entitlement of its category, which Apple grants on request, while Android Auto and Android Automotive OS show the apps of the categories of the Car App Library through its templates. The system draws the templates, and only a navigation app draws its own map.

## Kinds that run outside the app

### App extensions and widgets

Widgets, notification service extensions, share extensions, keyboards and the other app extensions of Apple platforms run in a process of their own with a small memory budget, which `apple.appExtension` contributions declare with their sources. An extension never runs the engine: it is written with the frameworks of the system, such as WidgetKit and SwiftUI, and shares data with the app through an App Group, which `apple.entitlements` declares for the app and the extension. The widgets of Android draw with the remote views of the system, which a plugin declares in its module, and never draw with the engine either.

### Watch apps and App Clips

A plugin brings the watch app of an app through a [`companionApp`](../reference/plugin-json.md#types-of-the-core) contribution, a watchOS app in SwiftUI that the iPhone app embeds or a Wear OS module of Android. The watch app is written with the frameworks of its system and exchanges messages with the app of the phone through the native parts of the plugin. An [`appVariant`](../reference/plugin-json.md#app-variants) contribution brings the App Clip of an iPhone app, which runs the engine with part of the content of the app.

### Content delivery

A plugin of a store delivers packs of the content that the store installs apart from the app, Background Assets on Apple platforms through `apple.assetPacks` and Play Asset Delivery on Android through `android.assetPacks`, and hands them to the content manager as a pack source, so the code that loads an asset never knows where it came from, as [Delivery](../content/content.md#delivery) explains. Google Play serves no instant apps, so no plugin delivers a part of an app to Android before the app is installed.

## Kinds that extend the engine

The engine part of a plugin reaches every subsystem through the services and registries of the plugin contract, the same that the built-in parts use, as [Replacing a built-in](../core/plugins.md#replacing-a-built-in) explains. A closed plugin ships its engine part as prebuilt binaries for each target, as [Prebuilt engine parts](plugins.md#prebuilt-engine-parts) explains.

| Kind | What it adds | Services |
| --- | --- | --- |
| Renderer passes and effects | Passes, materials with the parameters they share, effects of the screen, post effects and tone mappings of 3D, canvases, draw lists, Tiled maps, crowds of sprites and materials of 2D and sources of the frame. | `haylen.graphics3d.Passes3D`, `Materials3D`, `Parameters3D`, `ViewEffects3D`, `PostEffects3D`, `ToneMappings3D`, `haylen.graphics2d.Canvases2D`, `DrawLists2D`, `TileMaps2D`, `AnimatedBatches2D`, `Materials2D`, `haylen.graphics.FrameSources` |
| Physics and navigation | A physics engine or a navigation mesh of its own in place of the built-in one, in 2D and in 3D, and the paths, the crowds and the agents of the app. | `haylen.physics2d.Backends2D`, `Shapes2D`, `haylen.physics3d.Backends3D`, `haylen.navigation2d.Backends2D`, `NavMeshes2D`, `Agents2D`, `haylen.navigation3d.Backends3D`, `NavMeshes3D`, `Agents3D` |
| Text and images | Font formats, shapers of text, language segmenters, families of fonts, and decoders of image and video files. | `haylen.text.FontFormats`, `Shapers`, `LanguageSegmenters`, `FontFamilies`, `haylen.graphics.ImageDecoders`, `VideoDecoders` |
| Animation | Kinds of tracks and of blend nodes, and kinds of skeleton modifiers of 2D and 3D, such as a solver of inverse kinematics or a cape that swings, the layers, poses and events of the characters, the state graphs that pick what they play, the skeletons, clips and atlases that they play, and the timelines of cinema scenes. | `haylen.animation.Tracks`, `BlendNodes`, `StateGraphs`, `StateGraphPlayers`, `haylen.animation2d.SkeletonModifiers2D`, `Animators2D`, `SpriteAnimators2D`, `Skeletons2D`, `SpriteAtlases2D`, `haylen.animation3d.SkeletonModifiers3D`, `Animators3D`, `Skeletons3D`, `Clips3D`, `Timelines3D`, `TimelinePlayers3D` |
| Audio | Decoders of sound formats, effects and spatializers on the mixer, the sound files of the app, and the effects of the engine set by number. | `haylen.audio.Decoders`, `haylen.audio.Mixer`, `haylen.audio.Sounds`, `haylen.audio.Effects` |
| Asset types and files | Types of assets with their decoders, [converters](../content/loading.md#files-of-other-formats) of files into those that a type reads, readers of extensions of glTF, mounts over the package, such as a mod, and file systems by scheme. A plugin that loads models of another format than glTF names their files in an [`assetFormat`](../reference/plugin-json.md#types-of-the-core) contribution, so the tooling keeps them as they are. A plugin [reads the files of the app](../core/architecture.md#reading-files-from-a-plugin) itself in ranges. | `haylen.assets.Types`, `haylen.gltf.Extensions3D`, `haylen.io.Files`, `haylen.io.Mounts`, `haylen.io.FileSystems` |
| Input | Devices, filters, gesture recognizers, glyph sets, settings and virtual gamepads. | `haylen.input.Devices`, `Filters`, `Recognizers`, `GlyphSets`, `Settings`, `VirtualGamepads` |
| XR | Runtimes of headsets, extensions of their sessions and the sessions themselves. | `haylen.xr.Runtimes`, `Extensions`, `Sessions` |
| Network | Transports, matchmakers and authenticators of the multiplayer layer, and interceptors of the HTTP requests of the app, its scripts and its content, such as a sign-in, a cache or a log. A plugin also [opens WebSockets, TCP connections and UDP sockets](../network/networking.md#sockets-of-plugins), [opens the sessions of the engine](../network/architecture.md#sessions-of-plugins) itself and [shares peers](../network/architecture.md#shared-peers) with the app. | `haylen.net.Transports`, `Matchmakers`, `Authenticators`, `HttpInterceptors`, `Sockets`, `Sessions`, `Peers`, `Lobbies`, `ConnectTokens` |
| Tools of development | Windows of the debug overlay, console commands, monitors, roots of the inspector, debug drawings and handlers of hot reload. | `haylen.debug.Windows`, `ConsoleCommands`, `Monitors`, `InspectorRoots`, `Drawings`, `haylen.platform.ReloadHandlers` |
| Lua | Modules of the plugin, replacements of modules of the engine, searchers of modules and autoloads. | `haylen.lua.Modules`, `Searchers`, `Autoloads` |
| Content keys | The keys that open a protected release, such as the keys that an online service gives once the player signed in. | `haylen.content.KeyProviders` |

A plugin of the process scope, which the `processEntry` of the engine part of `plugin.json` names, starts once in the process before the first app and outlives every engine, such as a plugin that gives content keys or follows the launch phases of the platform, as [Scopes](../core/plugins.md#scopes) explains.

## Kinds that change how apps are made

### Language runtimes

A language runtime runs the apps whose `kind` names its language, through the registry `haylen.core.Applications` and a `languageRuntime` contribution that names the folder, the extensions and the entry of the sources and the compiler that turns them into the code that a release ships, as [Language runtimes](../core/languages.md) explains. iOS, iPadOS, tvOS and visionOS let no app write executable memory, so a runtime that compiles while it runs declares only the mode `justInTime` and the tooling refuses it for those targets, while a runtime that compiles ahead of time or interprets runs everywhere. The App Store and Google Play let an app download code that changes what it does only within the limits of their rules, so a runtime runs the code that ships with the app. In development, the runtime adds a handler of hot reload for the folder and the extensions of its sources, which decides how a saved source reloads, as [reload handlers](../core/lua.md#reload-handlers) describes.

### Tool extensions

A tool extension adds a step to the tooling, such as an importer of a format, a compiler of shaders or sources, a processor of assets, a package format, a signer that keeps its key on a server, an uploader of symbols or a command of the plugin, through a `toolExtension` contribution, as [Tool extensions](../tools/extensions.md) explains. It runs on the machine that builds, never in the app.

### Editor extensions

An editor extension shows the types of a plugin in a web editor the way the plugin wants them seen, such as a curve editor for a property of a terrain, handles that move the points of a path over the view of the app, a panel with a palette of tiles or a command that bakes something. Its editor module, which a `web.editorModule` contribution names, adds inspectors, property editors and gizmos by the name of a type and panels and commands by names of the plugin, and reads the app through the requests of the editor contract, as [Extending the editor](../tools/build.md#extending-the-editor) explains. It runs only in an editor, so the site of an app never carries it.

### Console plugins

A plugin of a console brings the users and sign-in, achievements, store, saves of each user, storage quota, controller setup and button glyphs of that console through the plugin contract, and lives in a private repository next to the port of the console, since the SDK of a console keeps its code private, as [Ports](ports.md) explains.

## Limits that no plugin crosses

Some limits belong to the platforms, and a plugin handles each one as what it is: it leaves the platform out of its `platforms`, or it answers `unsupported` with the reason.

| Limit | Platforms | What a plugin does |
| --- | --- | --- |
| Protected video never becomes a texture. | Every platform | It shows the video in a native view. |
| An app extension never runs the engine. | Apple platforms, Android | It draws with the frameworks of the system and shares data through an App Group or the storage of the app. |
| No web view for apps. | tvOS | It leaves `tvos` out. |
| The elements that a screen reader finds inside a web page stay where the page was when the app moves its view, also in a plain app of UIKit that scrolls a scroll view from code. WebKit hears of the new place only as a finger scrolls a scroll view of UIKit around the page or as the page changes its size, and taps reach the right place all the while. | iOS, iPadOS | It keeps a page that a screen reader reads out of lists that scroll, such as on a screen of its own. |
| No executable memory for apps. | iOS, iPadOS, tvOS, visionOS | A language runtime compiles ahead of time or interprets. |
| No instant apps. | Android | It delivers content through asset packs of an installed app. |
| Prompts, pickers, share sheets and fullscreen only after a gesture. | Web | It lists the methods in `userActivation`. |
| Push messages only for a site on the home screen. | Safari on iOS and iPadOS | It answers `unsupported` with the reason in a browser tab. |
| CarPlay only for the categories that Apple grants. | iOS | It declares the entitlement of its category. |
