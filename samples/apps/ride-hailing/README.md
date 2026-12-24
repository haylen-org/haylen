# 🚕 Haylen Rides

Haylen Rides is an app sample of a ride service in a made-up city: a day map of the city that fills the screen with live traffic, the search among 565 places, six kinds of ride with their prices and times, the whole trip from the search for a driver to the rating, 520 past trips, a wallet and an account behind a menu. It looks like a product of its kind in a sunny look of white sheets, ink and yellow over the map, and it works with a mouse, touch, a keyboard, gamepads and TV remotes on phones, tablets, desktops and televisions. Every place, driver and trip is fake data made from a seed, so the same city shows on every run.

## Running it

The commands run from the root of the repository:

| Where | Command |
| --- | --- |
| Desktop player with hot reload | `haylen app run samples/apps/ride-hailing` |
| macOS app | `haylen app run samples/apps/ride-hailing --target macos` |
| iPhone and iPad simulator | `haylen app run samples/apps/ride-hailing --target ios-simulator` |
| Apple TV simulator | `haylen app run samples/apps/ride-hailing --target tvos-simulator` |
| Android device or emulator | `haylen app run samples/apps/ride-hailing --target android --device <serial>` |
| Browser | `haylen app run samples/apps/ride-hailing --target web` |
| Headless player | `build/sdk/desktop-release/macos-arm64/bin/haylen-headless samples/apps/ride-hailing` |
| iOS CarPlay test | `haylen app test samples/apps/ride-hailing --target ios-simulator` |
| Android Automotive OS test | `haylen app test samples/apps/ride-hailing --target android --device <serial>` |

On the headless platform the app runs a tour by itself: it checks the trips, the guidance, the camera, the street names and the drawing of the maps of the car displays, searches a destination, compares the kinds of ride, requests one, follows the trip through the search, the driver on the way, the messages, the safety tools and the ride with its details in a sheet over the map, rates it with a tip, opens the menu, the trips, a past trip, the wallet and the account, opens links of the scheme and of the web, and requests a second ride that it cancels after the reasons and the alert, logs every step and quits.

## CarPlay

On iOS the app also shows its city on CarPlay through its local plugin [`rides-car`](plugins/rides-car/README.md), the way the leading navigation apps do. The app draws its own map on the whole car display, where CarPlay draws its map template, its panels and its buttons over it, in the Dashboard of CarPlay and in the instrument cluster of a car that has one, where CarPlay draws the next maneuver over it. The plugin adds each of them as a [display of the engine](../../../docs/platform/displays.md#displays-from-plugins) and holds the engine while CarPlay shows them, so the maps draw also while the phone shows another app or sleeps, and when the driver opens the app from the car before the phone. The module `source/car-display.lua` opens an output on each display as it connects, with a map of `source/car-map.lua` of its own, whose camera, names and night follow its display, and which draws:

- the city of the phone, with its traffic, its river and its bridges, under the route of the guidance with a casing and chevrons, the square pin of the destination and the car of the driver in the yellow of the app
- a camera that turns with the car and keeps more of the road ahead in view, closes in on the next turn as the car comes near it, glides when CarPlay shows or hides its panels and its bar, shows the whole trip north up beside the panel with room for the name of its destination while the driver previews it, and moves with a pan of CarPlay until `Done` brings it back to the car
- the names of the streets, the river and the destination, which keep their place in the city while they still fit in the free part of the display, so they move only with the map while the car drives and turns, and once one no longer fits there it hides for a moment and fades in at a new place
- a day palette of the map of the phone and a calm night palette of dark blocks, muted avenues and a yellow route, which take the content style of CarPlay at once and cross over half a second when it changes

The car of the driver waits at the corner of the rider. The trips go from the car to the saved places and to a station, a museum and a stadium of the city, and the module `source/car-guidance.lua` turns the route of the trip that the driver starts into its turns onto the named streets of the city and its arrival, with the lanes of each turn, and sends the distance and the time left as the car of `source/car-drive.lua` drives at city speed. A trip that arrives or that the driver ends leaves the car at a corner, from where the next trips start. CarPlay takes buttons only from its templates and gives the map no touch, so the engine renders the images of every button in the look of the app in `source/car-buttons.lua`: white badges with an ink glyph by day and dark badges with a yellow glyph by night for the zoom and pan buttons, and glyphs for the buttons of the bar, which CarPlay tints like its own symbols. Android Auto and Android Automotive OS draw every button themselves and tint its image, so there the zoom and pan buttons take their glyphs alone too.

To see it in the iOS Simulator, run the app on an iPhone simulator of iOS 18, open that simulator in the Simulator app of Xcode 26, attach its CarPlay display with I/O > External Displays > CarPlay and open Haylen Rides there. Its home button moves between the home screen of apps and the Dashboard, which shows the map of the app with the guidance, or with shortcuts to the first two trips while nothing guides. The plugin declares the entitlement `com.apple.developer.carplay-maps`, which the simulator honors, while a device needs a provisioning profile with that entitlement. Apple granted it to the bundle identifier `com.haylen.app.rides`, so a device run with a profile that holds it shows the car display on a real car. The [plugin](plugins/rides-car/README.md#limits) lists the limits of the CarPlay simulator, and `ui-tests/apple/CarPlayTests.swift` connects the car again, opens the app on the car display, previews the trips, opens one from the Dashboard and follows its guidance with the phone on its Home Screen, before and after the app opened on the phone. It also ends the app in the app switcher of the phone, after which CarPlay goes back to its home screen of apps and starts the app again for its scenes, and opens the app again on the car display.

## Android Auto

On Android the same plugin shows the city on Android Auto and on Android Automotive OS as a navigation app of the Car App Library of AndroidX. The car draws its navigation template with the buttons `Routes` and `End`, the zoom and pan buttons, the trips with their times and distances and the steps of the guidance with their lanes, and the app draws the same map of `source/car-map.lua` on the whole surface of the car under them, on the display `rides-car.androidAuto`. A pan of the map moves its camera, a pinch or a double tap zooms it, and the session of the car holds the engine, so the map keeps drawing while the phone shows another app or sleeps with its screen off.

To see it, connect a phone with Android 11 or later and the Android Auto app to a car, or to the desktop head unit of the Android SDK with the developer settings of Android Auto, run the app on that phone with `haylen app run samples/apps/ride-hailing --target android --device <serial>` and open Haylen Rides in the launcher of the car. On an emulator of Android Automotive OS the app runs on the car itself, and `ui-tests/android/CarDisplayTests.kt` opens the car app, previews the routes, starts the guidance of a trip, checks that the map draws the route and keeps moving while the window of the app is stopped behind the car app and ends the trip. The [plugin](plugins/rides-car/README.md#limits) lists the limits of Android Auto.

## Screens

| Screen | What it shows |
| --- | --- |
| Map | The map with the traffic and the rider, the round buttons of the menu and of the rider's place, and a sheet that asks where the rider is going, with the saved places, the recent destinations and the ride in progress. |
| Search | The pickup and the destination joined by a line, and a field that narrows the 565 places of the city in a recycled list as the person types, with the saved places first. |
| Ride | The route on the map with the pickup and the destination, and a sheet with the six kinds of ride with their prices and times, the payment and the request. A rider takes one ride at a time, so the button opens the ride in progress while one runs. |
| Trip | The radar while the app looks for a driver, the car of the driver coming to the pickup, waiting and riding the route, under a sheet with the stage, the minutes left in large numbers, the progress of the trip, the driver and the plate, the messages, the safety tools, the details, the share and the cancel, and the rating with a tip at the end. The cancel asks for the reason in an action sheet that points at its button and then asks once more in an alert. |
| Ride details | A sheet over the map that rests at half the screen and opens to nearly all of it, with the pickup and the destination, the driver and the car, the kind of ride, the payment and the fare. It leaves the map to the person, so the map still moves and zooms under it. |
| Menu | A panel that slides in from the left over the dimmed map with the rider, the trips, the wallet, the account and, where quitting closes the app, a button that quits it. |
| Trips | The 520 past trips in a recycled list under sticky months. |
| Trip details | The route on a map drawn into a render target that the page shows as a picture, the places, the driver and the receipt. |
| Wallet | The balance on a dark card with a dialog that adds funds, the ways to pay and the movements. A wallet that holds less than a ride costs leaves the payment to the first card, which a notice tells. |
| Account | The rider, an invitation with the illustration of the app, the safety options and the trusted contacts. |

## Links

The links of the scheme `haylenride` and of the web host `ride.example.com` open the pages of the menu over the map while the app runs, through the routes of `source/routes.lua`. A platform opens a link of the scheme once a plugin registers it, as the local plugin of [Haylen Music](../music-streaming/plugins/music-links/README.md) does for its own.

| Link | What it opens |
| --- | --- |
| `haylenride://map` | The map, with every page closed. |
| `haylenride://trips` | The trips over the map. |
| `haylenride://trip/12` | A past trip over the trips, so going back shows the trips and then the map. |
| `haylenride://wallet` | The wallet over the map. |
| `haylenride://account` | The account over the map. |
| `https://ride.example.com/trip/12` | The same pages from the web host, for every path above. |

A link to a trip the rider never took, such as `haylenride://trip/99999`, shows a page that says so, and a link that no route matches leaves the app as it is.

## Controls

| Action | Keyboard and mouse | Gamepad | Touch | TV remote |
| --- | --- | --- | --- | --- |
| Move between controls and cells | The arrows and Tab, or the pointer | The directional pad and the left stick | A tap | The directions |
| Press | Enter, Space or a click | The south button | A tap | Select or a click |
| Go back, close the menu | Escape or the back button | The east button | The back button or a tap beside the menu | Back or Menu |
| Pan and zoom the map | A drag and the wheel | The button that shows the whole route | A drag and a pinch | The button that shows the whole route |

## How it works

The app follows the [navigation](../../../docs/ui/navigation.md) of the engine. It has no tab bar: the map is the first screen of one stack over the whole screen, whose steps of a ride change their sheet over the map with a cross fade, and whose pages of the menu slide over the map. A round button presents the menu as a drawer that slides in from the start of the screen over the dimmed map, and a tap beside it, Escape and the back button close it. `Shell.openPage` opens a page of the menu through its route, right over the map with the menu closed, and a ride again from a past trip starts over the map too, so going back always returns to the map. Every step of a ride shows in the sheet of `Shell.sheet`, a white card that floats at the bottom of a phone with a handle, or as a panel at the top left of a wide window, and `Shell.replace` puts the ride in the place of the search and the trip in the place of the ride. The screens of `source/screens/` are classes of `ui.Screen` built on the base of `source/page.lua`: the steps of a ride draw the map behind their GUI, and the pages cover it with the background of the theme.

- The autoload `source/rides.lua` holds the trip in progress and moves it through its stages on every screen: five seconds of search, the driver riding the route from where they are to the pickup, five seconds at the pickup and the ride to the destination, with the times of the routes from their lengths. Every change of the trip emits `tripChanged` on [`haylen.events`](../../../docs/lua-api/events.md), which the map, the trip and the trips hear, and every stage that begins shows a notice.
- The traffic of `source/traffic.lua` is 36 cars that ride the shortest routes between random corners of the city and pick a new route when they arrive. The autoload advances it, so the map is alive behind every screen.
- The module `source/map-view.lua` fits a part of the city into the room the sheet leaves, follows drags, the wheel and pinches, and draws the day map, the cars seen from above, the route with a white casing, the pickup and the destination with their labels, the pulse of the rider and the radar of the search with [`haylen.graphics2d`](../../../docs/lua-api/graphics2d.md) in a world canvas behind the GUI. Every mark keeps its size in UI units at every zoom, so it stays as large as the interface around it on every screen, and a block of the city never spans more than 110 points, so a short route never fills a large window with a few blocks.
- The kinds of ride are a `collection` with single selection that follows the focus, so a remote picks a kind by moving to it, and the request button names it with its price.
- The router of `source/routes.lua`, `ui.newRouter` over the stack with `restore = true`, turns links into the pages of the menu, and the pages and past trips that the person opens go through it too, so it builds the stack again after the system ended the app. The route of a trip names the trips as its parent, so a link to a trip lies over the list of the trips.
- The details of a ride are a sheet of `ui.present` with the detents `medium` and `large` and `modal = false`, so the map under it takes drags, the wheel and pinches, and on a wide window it keeps its detents along the bottom as a page sheet, as the [navigation guide](../../../docs/ui/navigation.md#sheets-and-their-detents) describes. The reasons to cancel are an action sheet of `ui.presentAlert`, and the alert after it has a destructive action.
- The map of a past trip is drawn into a render target every frame, which `ui.setImage` names, so an `image` node shows it with rounded corners inside the scroll of the page, and its view keeps inside the city.

## Style guide

| Part | Rule |
| --- | --- |
| Palette | White `#FFFFFF` sheets with a soft gray `#F2F2EF` for fields and round actions, ink `#15161A` for the text, the route, the pins and the wallet card, gray `#686A72` for the quiet text, yellow `#FFC629` for the primary buttons, the car of the driver, the radar and the progress of a trip, and a blue `#2F6BFF` dot for the rider. |
| Map | Warm ground `#E9E6DC`, white streets with edges `#D9D4C8`, pale yellow avenues `#FFEBAE`, blocks `#F3F1EA` with buildings in four warm grays, green parks `#C6E6B2` with trees, a blue river `#A9D9EF` with white bridges, and the cars of the traffic in soft white, sky, coral, mint and lilac, outlined in ink. |
| Type scale | Barlow, in its regular and semibold faces. Captions 19 units, body 23, labels 23 in semibold, headings 32, titles 43 and the minutes left of a trip and the balance 64, sizes of the em square, which the theme takes as they are, about 14, 17, 17, 24, 32 and 48 points. |
| Spacing scale | Steps of 4, 8, 12, 16, 24, 32 and 48 UI units. Sheets keep 24 inside and float 8 from the edges of a phone or 24 from the corner of a wide window, and the buttons over the map keep 16 from the edges. |
| Shapes | Sheets and cards with large corners of 28, rounded square controls of 16, chips of 12, and round buttons over the map and round actions in the sheets. |
| Sizes | Controls 64 tall, the request 72 tall, buttons over the map of 64, the panel of a wide window 540 wide and pages at most 820 wide. |
| Rides | `content/rides/`: six SVG illustrations of 240 by 140 units on a transparent background, a vehicle of each kind seen from the side with a soft shadow, in the style of the repository with the navy outline `#1E1B33`. |
| Icons | `content/icons/`: bold geometric icons of 24 units with strokes of 2.4 in `currentColor`, which the buttons, `ui.icon` and the items of lists tint. |
| Logo | `content/images/logo.svg`: a dark pin at the end of a dashed road on a yellow tile with the navy outline. |
| Illustration | `content/images/hero.png`: the one painted image of the app, a little yellow car on a winding road toward a dark pin under the sun, generated with the `codex` command line and its `$imagegen` skill in 1024 by 768 pixels with a transparent background and scaled to 768 by 576. It shows on the invitation of the account. |

## Package layout

```text
ride-hailing/
  haylen.json               Window with the status bar in dark content, physical UI scale, any orientation, Android 10 as the oldest system of Android, the rides autoload, the plugin of the car and the identifier.
  source/
    main.lua             Registers the theme and starts the shell.
    style.lua            The palette of the screens and of the map, the type scale, the spacing scale, the shapes and the theme.
    shell.lua            Navigation, messages, the buttons over the map, the sheets and the headers.
    routes.lua           The routes of the links.
    page.lua             The base of every screen, a class of "ui.Screen".
    rides.lua            The kinds of ride, the trip in progress, the past trips and the wallet, an autoload.
    traffic.lua          The cars of the city.
    map-view.lua         The camera and the drawing of the map.
    city.lua             The city: its blocks, its named streets, its routes and its drawing.
    random.lua           The seeded generator of the fake data.
    tour.lua             The automatic run of the headless platform.
    car-display.lua      The maps of the displays of the car, their outputs and the zoom of their buttons and pinches.
    car-drive.lua        The car of the driver on the car display.
    car-guidance.lua     The trips, maneuvers and progress that the car display shows.
    car-map.lua          The map of a display of the car with its camera, street names and palettes.
    car-buttons.lua      The images of the buttons of the car display.
    car-checks.lua       The checks of the car displays that the tour runs.
    data/places.lua      The places of the city and the saved places.
    screens/             Map, search, ride, trip, menu, trips, trip details, wallet and account.
  plugins/rides-car/       The scenes of the car display, the Dashboard and the instrument cluster of CarPlay, the map template, the trip previews and the navigation session on iOS, and the car app of Android Auto and Android Automotive OS with its map, routes and guidance on Android.
  ui-tests/apple/          The CarPlay test.
  ui-tests/android/        The test of the car display of Android Automotive OS.
  content/
    rides/               The vehicles of the kinds of ride.
    icons/               The icons.
    images/              The logo and the illustration.
    fonts/               Barlow and its license.
```
