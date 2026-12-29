# ⌚ Native Watch

A local plugin of the [test project](../../README.md) that its build profile `watch` adds, which brings a watch app to the iPhone app through the contribution [`companionApp`](../../../../docs/reference/plugin-json.md#companion-apps). The watch app asks the iPhone app a question through WatchConnectivity, which wakes the app in the background when it does not run, and shows the answer of its Lua. The engine runs on no Apple Watch, so the watch app is SwiftUI, and the plugin runs on iPhones alone. The UI tests of `ui-tests/watchos` drive it on the watch simulator paired with the iPhone simulator, as [the UI tests of watches](../../../../docs/tools/testing.md#watches) describe:

```sh
haylen app test samples/tests --target ios-simulator --profile watch --ui-test WatchMessageTests
```

## Lua API

```lua
local haylen = require('haylen')
local watch = require('native-watch')

watch.onMessage(function(text)
    return 'Lua answered ' .. text .. ', started for ' .. haylen.launchReason()
end, {owner = self})
```

| Function | Meaning |
| --- | --- |
| `watch.supported()` | Whether the native part of the plugin runs on this platform, which only iPhones load. |
| `watch.onMessage(answer, options)` | Calls `answer(text)` for every question of the watch app until `options.owner` ends, and sends the text it returns back to the watch. A question that woke the app waits for the first listener. |
| `watch.on('answerFailed', listener, options)` | Calls `listener(failure)` with `{id, message}` when the watch did not take the sentence that the native part sends for a question that Lua left unanswered. |

## How a message wakes the app

| Step | What happens |
| --- | --- |
| Launch | The native part activates the session of WatchConnectivity in `start(with:)`, which runs while the app launches, so the session is ready for a message that launched the app in the background. |
| Message | The watch app sends `{id, text}` with `sendMessage`, which wakes the iPhone app in the background. The native part holds the engine with the reason `'companion'`, which starts the app without a window when none runs, so `haylen.launchReason()` returns `'companion'`, and sends the retained event `message`. |
| Answer | Lua calls the method `reply` with the answer, which the native part sends to the watch with `sendMessage`. The watch confirms that it took it, and the hold of the message ends. |
| Bound | A question that Lua leaves unanswered for 20 seconds gets the sentence `The app of the phone did not answer within 20 seconds.`, and the hold ends. |
