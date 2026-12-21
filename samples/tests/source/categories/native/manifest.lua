-- The tests of the category in menu order.
return {
    prefix = 'NAT',
    title = 'Native libraries',
    description = 'The test library of the engine called through "haylen.native" and Varn "ffi" and its callbacks, the bridge handlers of an engine part, a static library on iOS, Mac Catalyst, tvOS and visionOS and the handlers of each platform.',
    tests = {
        {code = 'NAT-001', dimension = '2d', title = 'Calls', description = 'Numbers, text, structs by value and by pointer, and buffers of the test library through Varn "ffi".', module = 'calls'},
        {code = 'NAT-002', dimension = '2d', title = 'Callbacks', description = 'Callbacks that run during the call, at the next frame and from a thread of the library.', module = 'callbacks'},
        {code = 'NAT-003', dimension = '2d', title = 'Engine part handlers', description = 'Handlers and events that the engine part of a plugin adds through the contract, with typed errors, timeouts and cancellation.', module = 'library-handlers'},
        {code = 'NAT-004', dimension = '2d', title = 'Static library', description = 'The library linked statically into an app of iOS, Mac Catalyst, tvOS or visionOS and found through its symbol table.', module = 'static-library', platforms = {'ios', 'tvos'}, unsupported = {
            macos = 'Static libraries link into the apps of iOS, Mac Catalyst, tvOS and visionOS, and macOS loads the dynamic library.',
            windows = 'Static libraries link into the apps of iOS, Mac Catalyst, tvOS and visionOS, and Windows loads the dynamic library.',
            linux = 'Static libraries link into the apps of iOS, Mac Catalyst, tvOS and visionOS, and Linux loads the dynamic library.',
            android = 'Static libraries link into the apps of iOS, Mac Catalyst, tvOS and visionOS, and Android loads the dynamic library.',
            web = 'The browser links no native libraries.',
            headless = 'Static libraries link into the apps of iOS, Mac Catalyst, tvOS and visionOS, and the headless platform loads the dynamic library.',
        }},
        {code = 'NAT-005', dimension = '2d', title = 'Platform handlers', description = 'Kotlin, Java, Swift and JavaScript handlers that answer, refuse, throw and stop when the app cancels.', module = 'platform-handlers', platforms = {'macos', 'ios', 'tvos', 'android', 'web'}, unsupported = {
            windows = 'The plugin "platform-handlers" has no native part for Windows.',
            linux = 'The plugin "platform-handlers" has no native part for Linux.',
            headless = 'The headless platform loads no native parts of plugins.',
        }},
    },
}
