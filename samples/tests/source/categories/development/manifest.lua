-- The tests of the category in menu order.
return {
    prefix = 'DEV',
    title = 'Development',
    description = 'Hot reload of Lua modules in place with the state of the app, their hooks and kept values, the error screen that a saved fix resumes from, assets that reload while the app runs, and the errors of every kind of code with the return to the app, the developer console, the inspector, the debugger, profiler traces, GPU captures and crash reports.',
    content = {'plugins/file.svg', 'sprites/sheets/walker.png', 'tiled/tiles/terrain.png'},
    tests = {
        {code = 'DEV-001', dimension = '2d', title = 'Module reload', description = 'A greeting from a module that reloads in place while a counter keeps counting.', module = 'module-reload'},
        {code = 'DEV-002', dimension = '2d', title = 'Classes', description = 'Walkers of a class that take its new methods in place, with their positions kept.', module = 'classes'},
        {code = 'DEV-003', dimension = '2d', title = 'Callbacks', description = 'Timers with a module function, a closure made at run time and a call through a table, after a reload.', module = 'callbacks'},
        {code = 'DEV-004', dimension = '2d', title = 'Hooks and kept values', description = 'The reloaded hook, a kept signal whose listener never doubles and the reloads the event bus reports.', module = 'hooks'},
        {code = 'DEV-005', dimension = '2d', title = 'Resume after a fix', description = 'An error in an update that saving the fix resumes from, with the state of the test kept.', module = 'resume'},
        {code = 'DEV-006', dimension = '2d', title = 'Assets', description = 'JSON and the texts of a language that reload in place, with the asset events of each save.', module = 'assets'},
        {code = 'DEV-007', dimension = '2d', title = 'Errors and recovery', description = 'Errors of scene hooks, tasks, timers, tweens, signals, events, bridge answers, asset loads, sockets and buttons on the error screen with their stack, and the return to the app.', module = 'errors'},
        {code = 'DEV-008', dimension = '2d', title = 'Developer console', description = 'Commands of the test with typed arguments, lines run from code with their results and errors, and the list of commands that the console of the terminal completes from.', module = 'console'},
        {code = 'DEV-009', dimension = '2d', title = 'Profiler traces', description = 'A trace of 60 frames with the scopes of the frame, the jobs of the workers, the read, decode and create steps of an asset load and the time of the GPU, written to user storage and counted by kind.', module = 'traces'},
        {code = 'DEV-010', dimension = '2d', title = 'Crashes and breadcrumbs', description = 'Breadcrumbs with their event, the report of the native crash that ended the last run and a button that crashes the app.', module = 'crashes'},
        {code = 'DEV-011', dimension = '2d', title = 'Inspector', description = 'A watched table and camera listed and edited through the inspector, an edit that a setter refuses and the inspector window.', module = 'inspector'},
        {code = 'DEV-012', dimension = '2d', title = 'Debugger', description = 'A counter whose function takes a breakpoint of an attached editor and a button that halts the app with "debug.breakpoint".', module = 'debugger'},
        {code = 'DEV-013', dimension = '2d', title = 'GPU captures', description = 'The capture tool of the graphics API and buttons that capture the next frames of the GPU into user storage, with the path of each capture or the reason a platform has no capture tool.', module = 'gpu-captures'},
    },
}
