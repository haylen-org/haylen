# 📖 `haylen.system`

The module `haylen.system` tells what the device and its operating system are, and follows the theme, the battery, the power saving mode, the thermal state, the time zone and the languages of the system. It also offers services that every system has. It reads the licenses of what the app ships, and it reads and writes the clipboard, whose calls the system may refuse, as the [failures](#failures) describe. Use it to know the languages the person prefers, to match the colors of the app to the system, and to do less work on a low battery, while the system saves power or while the device runs hot. Optional capabilities of the device, such as the camera, the location, opening links, vibrating, native dialogs or the controls of the system that show what the app plays, live in plugins with the permissions that they need, and the methods of the app and its plugins live in [`haylen.bridge`](bridge.md).

```lua
local system = require('haylen.system')
```

The platform reads what the device is once, when the first app of the process starts. It reads the theme, the battery, the power saving mode, the thermal state, the time zone and the languages whenever the system reports a change. The engine publishes each change once, at the start of the next frame, as the [events](#events) `systemThemeChanged`, `batteryChanged`, `powerSavingChanged`, `thermalStateChanged`, `timeZoneChanged` and `systemLanguagesChanged`.

## Functions

### system.info()

Returns a new table that describes the device. A value that the platform does not report is `nil`, never a guess, so code checks each value it relies on. The [platforms](#platforms) section tells what each platform reports.

| Field | Type | Meaning |
| --- | --- | --- |
| `os` | string | The operating system: `'macOs'`, `'windows'`, `'linux'`, `'ios'`, `'ipadOs'`, `'tvOs'`, `'visionOs'`, `'android'`, `'web'`, or `'port'` on a [port](../platform/ports.md) to another platform, whose name [`haylen.platform`](haylen.md#haylenplatform) gives. It names the system that really runs, so a Mac Catalyst app reads `'macOs'` and an app on Apple Vision Pro `'visionOs'`, while [`haylen.platform`](haylen.md#haylenplatform) is `'ios'` in both. |
| `osVersion` | string or `nil` | The version of the operating system, such as `'15.5'` on macOS, `'18.5'` on iOS, `'15'` on Android, `'10.0.26100'` on Windows or `'Ubuntu 24.04.1 LTS (Linux 6.8.0-45-generic)'` on Linux. On the web it is the system that runs the browser with its version, such as `'macOS 15.5.0'`, where the browser tells it. |
| `deviceModel` | string or `nil` | The model identifier, such as `'Mac15,11'` or `'iPhone16,1'`. |
| `manufacturer` | string or `nil` | The maker of the device, such as `'Apple'` or `'Google'`. |
| `deviceKind` | string | `'desktop'`, `'phone'`, `'tablet'`, `'tv'`, `'watch'` on a watch of Wear OS, `'car'` in a car with Android Automotive OS, `'headset'` on Apple Vision Pro and on a headset with Android, or `'browser'`. |
| `cpuName` | string or `nil` | The name of the processor, such as `'Apple M3 Pro'`. |
| `cpuCores` | integer or `nil` | The number of logical processor cores. |
| `architecture` | string | The processor architecture that the app runs on: `'arm64'`, `'arm'`, `'x64'`, `'x86'`, `'wasm32'` or `'wasm64'`. It is the architecture of the build of the app. So a 32-bit Android library on a 64-bit phone reports `'arm'`, and a Mac app that Rosetta translates reports `'x64'`. |
| `bits` | integer | The width of the pointers of the app, `32` or `64`. |
| `memoryBytes` | integer or `nil` | The total memory of the device in bytes. |
| `scrollFriction` | number or `nil` | The friction by which the lists of Android slow a fling, `0.015` unless the maker of the device set another one. |
| `touchSlop` | number or `nil` | The points of the screen that a finger travels before the system takes the press for a drag: `10` on iPhones and iPads, and `8` on Android unless the maker set another distance. |
| `minimumFlingSpeed` | number or `nil` | The slowest fling of the lists of Android, in points of the screen per second, `50` unless the maker set another speed. |
| `maximumFlingSpeed` | number or `nil` | The fastest fling of the lists of Android, in points of the screen per second, `8000` unless the maker set another speed. |
| `touchTarget` | number or `nil` | The least width and height of what a finger presses, in points of the screen, as the guidelines of the system ask for: `44` on iPhones and iPads, `60` on Apple Vision Pro, `48` on Android, `76` in a car with Android Automotive OS and `40` on Windows. The controls of the UI [already follow it](../ui/pointer.md#touch-targets). |
| `gpuName` | string or `nil` | The GPU that the graphics device of the engine runs on, as its graphics API names it. That is the Metal device, the adapter of Direct3D 11, the `GL_RENDERER` string of OpenGL, or on WebGL 2 the renderer that `WEBGL_debug_renderer_info` unmasks where the browser offers it. On WebGPU it is the adapter info, whose description the vendor and the architecture replace where the browser leaves it empty. |

The four from `scrollFriction` to `maximumFlingSpeed` say how the lists of the system take a finger. Android tells them all, and iPhones and iPads only `touchSlop`, so the others are `nil` there and all four on every other platform. The UI already follows them, so its lists drag and fling as those of the other apps on the device. An app reads them only to move something of its own the way the lists move. A maker may set a number that no list works with, such as a friction of `0`, with which a list never stops. Then the field is `nil`, the log warns with the number and the range that Haylen works with, and the UI uses its own: a friction of `0.015`, a slop of `12` points and flings from `12` to `12000` points per second.

```lua
local system = require('haylen.system')

local info = system.info()
print(string.format('%s %s on a %s.', info.os, info.osVersion or '', info.deviceKind))
```

### system.languages()

Returns a new list of the languages that the person prefers on the device, most preferred first, as the app last heard at the start of a frame. Each one is a language tag in its canonical form, such as `'pt-BR'` or `'zh-Hans-CN'`, as [`localization.normalizeTag`](localization.md#localizationnormalizetagtag) writes it. The engine leaves out what the platform reports twice and, with a warning in the log, what is no language tag. The list is empty where the platform tells none. The event `systemLanguagesChanged` reports every change. The current language of [`haylen.localization`](localization.md) follows this list until the app picks one, and the [localization guide](../core/localization.md#where-the-languages-come-from) tells where each platform reads it.

```lua
local system = require('haylen.system')

local languages = system.languages()
print('The device prefers ' .. (languages[1] or 'no language it tells') .. '.')
```

### system.theme()

Returns `'light'` or `'dark'`, the colors that the system shows, as the app last heard at the start of a frame. The event `systemThemeChanged` reports every change.

```lua
local events = require('haylen.events')
local system = require('haylen.system')
local ui = require('haylen.ui')

ui.setTheme(system.theme())
events.on('systemThemeChanged', function(change)
    ui.setTheme(change.theme)
end)
```

### system.battery()

Returns a new table with the battery, as the app last heard of it at the start of a frame. The event `batteryChanged` reports every change.

| Field | Type | Meaning |
| --- | --- | --- |
| `level` | number or `nil` | The charge from 0 to 1, or `nil` where the platform does not tell it. |
| `charging` | boolean | Whether the battery charges. |
| `state` | string | `'charging'`, `'discharging'`, `'full'`, `'none'` for a device without a battery, or `'unknown'` where the platform does not tell it. |

```lua
local system = require('haylen.system')

local battery = system.battery()
if battery.state == 'discharging' and battery.level and battery.level < 0.2 then
    print('The battery is low, so the app draws fewer particles.')
end
```

### system.powerSaving()

Returns `true` while the power saving mode of the system is on, such as the low power mode of Apple platforms, the battery saver of Android and Windows or the power saver profile of Linux, `false` while it is off, and `nil` where the platform does not tell, as the [platforms](#platforms) section lists. The event `powerSavingChanged` reports every change. An app that saves power too draws fewer effects, lowers its frame rate with [`window.setFrameRate`](window.md#windowsetframerateframespersecond) or pauses work that can wait.

```lua
local events = require('haylen.events')
local system = require('haylen.system')
local window = require('haylen.window')

local function follow(enabled)
    window.setFrameRate(enabled and 30 or nil)
end

follow(system.powerSaving())
events.on('powerSavingChanged', function(change)
    follow(change.enabled)
end)
```

### system.thermalState()

Returns how hot the device runs as the system judges it, so the app draws less before the system slows the device down to cool it, and its frames stay smooth. The event `thermalStateChanged` reports every change. The [platforms](#platforms) section tells where each platform reads it.

| State | Meaning |
| --- | --- |
| `'nominal'` | The device runs cool, and the app needs to do nothing. |
| `'fair'` | The device runs a little warm. An app can stop work that can wait. |
| `'serious'` | The device runs hot and the system slows it down. An app lowers its quality, such as fewer shadows, effects and particles, or a lower frame rate. |
| `'critical'` | The device runs so hot that the system slows it down a lot to cool it. An app does as little as it can until the state comes down. |
| `'unknown'` | The platform does not tell. |

```lua
local events = require('haylen.events')
local system = require('haylen.system')
local window = require('haylen.window')

local function follow(state)
    window.setFrameRate((state == 'serious' or state == 'critical') and 30 or nil)
end

follow(system.thermalState())
events.on('thermalStateChanged', function(change)
    follow(change.state)
end)
```

### system.timeZone()

Returns the IANA name of the time zone of the device, such as `'America/Sao_Paulo'`, or `nil` where the platform does not tell it. The event `timeZoneChanged` reports every change, such as a traveler who lands in another zone, and the local times that [`localization.formatDate`](localization.md) writes follow the new zone from that event on.

```lua
local events = require('haylen.events')
local system = require('haylen.system')

print('The clock of the app runs in ' .. (system.timeZone() or 'an unknown zone') .. '.')
events.on('timeZoneChanged', function(change)
    print('The device moved to ' .. change.timeZone .. '.')
end)
```

### system.readClipboardAsync(options)

Reads the text on the clipboard of the system. It returns a Varn promise that resolves on a later frame with the text, or with an empty string when the clipboard holds no text. Some systems ask the person before an app reads text that another app wrote, and the promise waits for the answer. A refusal rejects with a [failure](#failures) of the code `'denied'` and the sentence that says why, since the clipboard has no permission of its own to check beforehand. The engine keeps up to 64 KiB of clipboard text on macOS, Windows, Linux and the Apple TV.

- iOS, iPadOS and visionOS ask the person whether the app may paste, or show their notice that the app pasted, as the settings of the app say.
- macOS 15.4 and later follow the setting of the pasteboard for the app, which may ask the person.
- Android gives the clipboard only to the app that has the focus.
- An Apple TV has no clipboard, so the text stays inside the app.
- Browsers read the clipboard only in a secure context, served over https or from localhost. Chromium asks the person the first time, and Safari and Firefox show a paste control at each read. Outside a secure context the promise rejects with the code `'unsupported'`.

A paste of the person into a field of the UI reads the clipboard on its own, without this function.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "system.readClipboardAsync" was cancelled.`, while a question that the system asks the person stays until the person answers.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local system = require('haylen.system')

async.spawn(function()
    local code, message = system.readClipboardAsync():await()
    if not code then
        print(message)
    elseif #code > 0 then
        print('Pasted the invite code ' .. code .. '.')
    end
end)
```

### system.writeClipboardAsync(text, options)

Puts `text` on the clipboard of the system. It returns a Varn promise that resolves on a later frame, with nothing once the text reached the clipboard. A `text` that is not a string raises a bad argument error, and bytes of `text` that are not UTF-8 reach the clipboard as U+FFFD.

Desktops, phones, tablets and TVs take the text at once, and an Apple TV keeps it inside the app. A browser writes the clipboard only for a page served over https or from localhost, which has the focus and an active input of the person. Browsers count a key, a press of the mouse and the lift of a finger as such an input, never the touch of a finger, and Safari starts a write only inside the handler of the input. So at each lift of a pointer and each key the page starts a write whose text the first copy of the app fills while the input is still active, and a write that no copy fills ends with nothing written. So a copy that a key or a button of the app asks for reaches the clipboard, since a button of [`haylen.ui`](ui.md) runs its action as the finger lifts, while a copy from the moment a finger touches the screen, or without an input of the person, rejects with a [failure](#failures) of the code `'denied'` and the reason of the browser. A page that is no secure context, such as one served over plain http from the address of another machine, has no clipboard in any browser, so the copy rejects with the code `'unsupported'` and a reason that names where the page comes from and says to open it over https or from localhost. Serve the page over https, or reach it as localhost, such as through `adb reverse` on an Android device.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "system.writeClipboardAsync" was cancelled.`, while the text may still reach the clipboard, since the system cannot take a write back.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local system = require('haylen.system')

local seed = 184467
async.spawn(function()
    local _, message = system.writeClipboardAsync('Island seed: ' .. seed):await()
    if message then
        print('The seed shows on the screen instead, because ' .. message)
    end
end)
```

### system.licensesAsync(options)

Reads the licenses of everything that the app ships, for a screen of credits. It returns a Varn promise that resolves on a later frame with a new list, the engine and its libraries first and the plugins of the app after them. Each entry is a table:

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | What the license covers, such as `'Haylen'`. |
| `license` | string | The SPDX name of the license, such as `'MIT'`. |
| `text` | string | The whole text of the license. |

The texts are files of the app that `haylen app build` places there, as [the notices of an app](../tools/distribution.md#the-notices-of-an-app) describe. A page downloads them from the folder `licenses/` next to its `haylen.js` when the app asks, so a page that is offline or a server without the folder `licenses/` rejects the promise. A call reads the files again each time, so a screen that shows them keeps the list.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "system.licensesAsync" was cancelled.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local system = require('haylen.system')

async.spawn(function()
    local licenses, message = system.licensesAsync():await()
    if not licenses then
        print(message)
        return
    end

    for _, entry in ipairs(licenses) do
        print(entry.name .. ' (' .. entry.license .. ')')
        print(entry.text)
    end
end)
```

### Failures

A promise of this module that a platform or the person refuses rejects with the message, and with a table that `await` returns as its third value. The table is `{code, message, data}`, and `code` is one of these.

| Code | When |
| --- | --- |
| `'denied'` | The person or the platform refused the call, such as a clipboard that the person did not allow or a browser that wants an input of the person first. The message names the capability and how to allow it again. |
| `'failed'` | A file of the licenses is missing, is damaged or did not download, and the message names it. |
| `'unsupported'` | The platform has no such capability, with the reason, or the project of the app lacks a requirement, which `data.missing` lists as `{kind, name, file, snippet}`. |

```lua
local async = require('async')
local system = require('haylen.system')

async.spawn(function()
    local text, message, failure = system.readClipboardAsync():await()
    if failure and failure.code == 'denied' then
        print(message)
    end
end)
```

### Platforms

This table tells where each platform reads the theme, the battery and what the device is. The [localization guide](../core/localization.md#where-the-languages-come-from) tells where each platform reads the languages.

| Platform | Theme | Battery | Device |
| --- | --- | --- | --- |
| macOS | The appearance of the app, with every change. | The power sources of the Mac, `'none'` on desktops without a battery. | The model, the processor, the memory and the version of the Mac. |
| iOS and iPadOS | The trait collection of the app, with every change. | The battery of the device, whose level the system updates about once a minute. | The model identifier, the version, the cores, the memory and the time zone. The simulator reports the model it simulates, and the processor and the memory of the Mac. |
| Mac Catalyst | The trait collection of the app, with every change. | The power sources of the Mac, `'none'` on desktops without a battery. | `'macOs'`, with the model, the processor, the memory and the version of the Mac. |
| tvOS | The trait collection of the app, with every change. | `'none'`, since TVs run on mains power. | The model identifier, the version, the cores and the memory. |
| visionOS | The trait collection of the app, with every change. | The battery of the device, as on iOS. | `'visionOs'`, with the model identifier, the version, the cores and the memory. The simulator reports the model it simulates, and the processor and the memory of the Mac. |
| Android | The night mode of the configuration of the application, with every change, also while no activity runs. | The sticky battery broadcast, heard for the whole process, with every change. It is `'none'` on devices without a battery, such as TVs. A plugged battery that Android keeps from charging counts as discharging. | The model and its maker, the processor where Android 12 and later name it, the cores, the memory, the version and the time zone. A TV is a device in the television mode or with the leanback feature. A headset is a device with the system feature `android.software.xr.api.spatial` of Android XR or `android.hardware.vr.headtracking`. A tablet is a device whose smallest screen side has 600 dp. A value that the device reports as unknown stays `nil`. |
| Web | The media query `prefers-color-scheme`, with every change. | The Battery Status API with every change, where the browser has it, which only Chromium browsers do. It is `'unknown'` elsewhere. A browser that cannot read a battery, as on a desktop without one, reports a full one. | What the browser tells, which it limits on purpose. That is the system it runs on with its version and the model of a phone through `navigator.userAgentData` where the browser has it, the cores, the memory that `navigator.deviceMemory` rounds and caps, and the time zone. The processor and the maker stay `nil`. |
| Windows | The app theme of the personalization settings, with every change. | The power status of the system, with every change that Windows announces, `'none'` on desktops without a battery. | The version of the kernel, the model and the maker of the computer and the processor from the registry, the cores, the memory and the time zone. The ICU of Windows 10 1903 and later gives the IANA name of the time zone. |
| Linux | The color scheme of the settings portal of the desktop, with every change, through GIO, which the engine loads at run time. Without GIO or the portal the theme stays `'light'` and never changes. | The display device of UPower, which sums up the batteries of the system and reports every change, through GIO, which the engine loads at run time. It is `'none'` without a battery, and without GIO or UPower the battery stays `'unknown'`. | The distribution of `os-release` with the release of the kernel, the model and the maker of the computer, the processor, which ARM processors often leave out, the cores, the memory, and the time zone of `TZ` or `/etc/localtime`. |

This table tells where each platform reads the power saving mode, the thermal state and the time zone.

| Platform | Power saving | Thermal state | Time zone |
| --- | --- | --- | --- |
| macOS, iOS, iPadOS, visionOS and Mac Catalyst | The low power mode of `NSProcessInfo`, with every change. | The thermal state of `NSProcessInfo`, with every change. | The time zone of the system, with every change. |
| tvOS | `false`, since a TV has no low power mode. | The thermal state of `NSProcessInfo`, with every change. | The time zone of the system, with every change. |
| Android | The battery saver of the power manager, with every change for the whole process. | The thermal status of the power manager from Android 10 on, with every change for the whole process. Light and moderate throttling count as `'fair'`, severe throttling as `'serious'`, and the statuses from critical to shutdown as `'critical'`. Older versions report none, so it stays `'unknown'`. | The default time zone, and the broadcast of every change for the whole process. |
| Web | `nil`, since browsers tell pages nothing about it. | `'unknown'`, since browsers tell pages nothing about it. | The time zone of `Intl`, which the page reads again each time it becomes visible or its window takes the focus, since browsers announce no change. |
| Windows | The battery saver of the power status, which Windows 11 calls the energy saver, with every change. | `'unknown'`, since Windows tells apps nothing about it. | The time zone of the system turned into its IANA name by the ICU of Windows, with every time change that the window hears. |
| Linux | The power saver profile of the power profile monitor of GIO, from GLib 2.70 on, with every change, and `nil` without it. | `'unknown'`, since Linux offers apps no thermal state of the system. The thermal zones of the kernel give temperatures, but not how the system judges them. | The zone of `TZ`, which stays for the process, or else the zone that `/etc/localtime` links to, with every change of the link that GIO sees. |

### Android permissions

The engine library of Android declares no permission, so the manifest of the app declares the ones that its features need. The Android backend declares these three in the manifest of every app that it generates, and an app that does not use one names it in `platforms.android.manifest.removedPermissions` of `haylen.json`, which leaves it out of the merged manifest. The permissions that plugins use, such as `android.permission.CAMERA` or `android.permission.ACCESS_LOCAL_NETWORK`, come with the manifest of their module, and the plugins ask the person for them. A feature whose permission is missing never crashes the app. It logs once, with the tag `haylen`, what is missing, and goes on without it.

| Permission | Feature | Without it |
| --- | --- | --- |
| `android.permission.VIBRATE` | The rumble of gamepads, [`input.rumble`](input.md#inputrumbleindex-options). | The gamepad never rumbles, which the log tells once as a warning. |
| `android.permission.ACCESS_NETWORK_STATE` | The network state of [`haylen.networkState()`](haylen.md#haylennetworkstate) and the events `networkOnline` and `networkOffline` of [`haylen.events`](events.md#engine-events), which the platform reports as `networkChanged`. | The engine never follows the network. The state stays `'unknown'` and the events never fire, which the log tells once at the info level. |
| `android.permission.INTERNET` | Network access: the `http` and `socket` modules of Varn and [`haylen.net`](net.md). | Connections fail. The `error` events of `haylen.net` sockets end with a sentence that names the missing permission and how to add it, while Varn reports what the system tells it. |

The [plugin guide](../platform/plugins.md#requirements) describes how plugins check their own requirements the same way.

## Events

The engine publishes these changes on [`haylen.events`](events.md#engine-events), once per change, at the start of the frame after the system reported it. An app that starts reads the current values, and it hears only the later changes.

| Event | When | Data |
| --- | --- | --- |
| `systemThemeChanged` | The system switched between light and dark colors. | `{theme}`, which is `'light'` or `'dark'`. |
| `batteryChanged` | The level, the charging or the state of the battery changed. | The table that `system.battery()` returns. |
| `powerSavingChanged` | The power saving mode of the system turned on or off. | `{enabled}`, the boolean that `system.powerSaving()` returns. |
| `thermalStateChanged` | The device runs hotter or cooler. | `{state}`, the state that `system.thermalState()` returns. |
| `timeZoneChanged` | The time zone of the device changed. | `{timeZone}`, the IANA name that `system.timeZone()` returns. |
| `systemLanguagesChanged` | The languages that the person prefers changed, such as when the person picked another language in the settings of the device. | `{languages}`, the list that `system.languages()` returns. |

```lua
local events = require('haylen.events')

events.on('batteryChanged', function(battery)
    print(string.format('The battery is %s at %s.', battery.state, battery.level and math.floor(battery.level * 100) .. '%' or 'an unknown level'))
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | Raised by `system.readClipboardAsync`, `system.writeClipboardAsync` and `system.licensesAsync`, as their sections explain. |
