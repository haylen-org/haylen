-- The tests of the category in menu order.
return {
    prefix = 'INP',
    title = 'Input',
    description = 'The keyboard, the mouse, touches, gestures, gamepads with their motion sensors, the action map, remapping, touch controls and a hero that every device moves.',
    tests = {
        {code = 'INP-001', dimension = '2d', title = 'Keyboard', description = 'Keys held, pressed and released, modifiers, key events with repeats and the text typed with the layout of the platform.', module = 'keyboard'},
        {code = 'INP-002', dimension = '2d', title = 'Mouse', description = 'Buttons, the wheel and the trackpad with their units and the scroll speed, the movement of a frame, cursor shapes, the modes of the mouse with their refusals and a finger acting as the mouse.', module = 'mouse', platforms = {'macos', 'windows', 'linux', 'ios', 'android', 'web', 'headless'}, unsupported = {tvos = 'Apple TV has no mouse or pointer, so there are no buttons, wheel, cursor or mouse modes to show.'}},
        {code = 'INP-003', dimension = '2d', title = 'Touch', description = 'Up to ten fingers drawn with their id, phase, trail and time on the screen, and the mouse acting as a finger.', module = 'touch', platforms = {'macos', 'windows', 'linux', 'ios', 'android', 'web', 'headless'}, unsupported = {tvos = 'Apple TV has no touch screen, so no finger lands on the stage.'}},
        {code = 'INP-004', dimension = '2d', title = 'Gestures', description = 'Taps, double taps, long presses and swipes, and pinches that zoom, turn and move a picture, with their thresholds.', module = 'gestures', platforms = {'macos', 'windows', 'linux', 'ios', 'android', 'web', 'headless'}, unsupported = {tvos = 'Apple TV has neither a touch screen nor a mouse to make the gestures on the stage.'}},
        {code = 'INP-005', dimension = '2d', title = 'Gamepads', description = 'Eight live controllers with sticks, triggers and buttons labeled as each controller labels them, their connections, rumbles of both motors and the dead zone.', module = 'gamepads'},
        {code = 'INP-006', dimension = '2d', title = 'Action map', description = 'Button, axis and vector actions bound to keys, mouse, gamepads and touch controls, and the last device used.', module = 'actions'},
        {code = 'INP-007', dimension = '2d', title = 'Remapping', description = 'Rebinding the controls with key captures, kept in the preferences for the next launch.', module = 'remap'},
        {code = 'INP-008', dimension = '2d', title = 'Touch controls', description = 'A touch stick in its fixed, floating and following modes and touch buttons that drive virtual inputs of the action map.', module = 'virtual'},
        {code = 'INP-010', dimension = '2d', title = 'Fixed steps', description = 'Presses counted in frames and in fixed steps at several time scales, where step edges count each press once, and a jump buffer that catches a press made just before landing.', module = 'steps'},
        {code = 'INP-011', dimension = '2d', title = 'Players', description = 'A seat for the keyboard and touch and one for each of eight gamepads, each with an action map that reads only its own devices, joined with the start button of its gamepad.', module = 'players'},
        {code = 'INP-012', dimension = '2d', title = 'Commands', description = 'A command buffer that types runs, a jump attack and specials from keys, gamepads and touch buttons that a sliding thumb presses in turn, with the kept command, its age, the facing and a freeze like hit stop.', module = 'commands'},
        {code = 'INP-013', dimension = '2d', title = 'Replay', description = 'A run recorded on fixed steps with the state of its random generator and replayed in place of the devices, with a hash of every step that shows the replay matches.', module = 'replay'},
        {code = 'INP-014', dimension = '2d', title = 'Gamepad motion', description = 'A ball that rolls with the tilt of a gamepad through the action map, the raw readings of the accelerometer, the gyroscope and the attitude of a gamepad, and the fingers on its touchpads.', module = 'gamepad-motion'},
        {code = 'INP-015', dimension = '2d', title = 'Stick focus', description = 'A compass of buttons whose focus the left stick moves in four directions, a push up with a sideways lean moving up, and the virtual controller of iPhones and iPads.', module = 'stick-focus'},
    },
}
