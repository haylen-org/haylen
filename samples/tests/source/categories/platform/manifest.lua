-- The tests of the category in menu order.
return {
    prefix = 'PLT',
    title = 'Platform',
    description = 'What the window and the device report, "haylen.system", every event of the platform, the displays, the outputs on other displays, the frame rate, the redraw on change, the pixel density, the age of the input on the screen and the apps that run inside the app.',
    tests = {
        {code = 'PLT-003', dimension = '2d', title = 'Window and device', description = 'Platform, graphics API, safe area, orientation, pointer, fullscreen, keeping the screen on, the on-screen keyboard and the network.', module = 'window'},
        {code = 'PLT-004', dimension = '2d', title = 'System', description = 'What "haylen.system" tells about the device, its theme, battery, power saving, thermal state and time zone with their changes, and a copy to the clipboard and a read of it.', module = 'system'},
        {code = 'PLT-006', dimension = '2d', title = 'Event checklist', description = 'Every event that comes from the platform, marked live as it fires, and the events this platform never sends with the reason.', module = 'event-checklist'},
        {code = 'PLT-007', dimension = '2d', title = 'Launching apps', description = 'A small app package that the test writes into its storage and launches in place of the project, which shows the single press it heard last and whose quit or return hold starts the project again.', module = 'launching'},
        {code = 'PLT-008', dimension = '2d', title = 'Displays', description = 'Every display where it sits with its id, scale, rate and modes, the window moved to another display, fullscreen on it and in its lowest mode, the window resized, and the events of the displays.', module = 'displays'},
        {code = 'PLT-009', dimension = '2d', title = 'Second display', description = 'A scoreboard on a display other than the one of the window, drawn into the target of an output every frame, with its preview, its events and the clicks on its window.', module = 'second-display'},
        {code = 'PLT-011', dimension = '2d', title = 'Frame rate', description = 'The app aiming for every refresh of the display or for 120, 60, 30 or 24 frames per second, with the frames it played in the last second, a ball that swings by the real time and a mark for each frame.', module = 'frame-rate'},
        {code = 'PLT-012', dimension = '2d', title = 'Pixel density', description = 'The framebuffer capped at 2, 1.5, 1 or 0.5 pixels in each point or taking every pixel of the display, with its size and scale, the points of the window that stay the same, and rings, hairlines and text that soften as the cap lowers.', module = 'pixel-density'},
        {code = 'PLT-013', dimension = '2d', title = 'Redraw', description = 'The app drawing in every frame or only in the frames that something changed in, with the frames it drew in the last second, a mark for each one, a box that a tween slides and a dial whose own code asks for its frames.', module = 'redraw'},
        {code = 'PLT-014', dimension = '2d', title = 'Input age', description = 'The time from the moment the platform read the input of a frame until the display showed it, where the graphics API reports it, against the bound of three frames of the display.', module = 'input-age'},
        {code = 'PLT-015', dimension = '2d', title = 'Embedded app', description = 'A small app package that the test writes into its storage and runs inside the project in a view, which hears the presses on the view and, once the view has the focus, the keys, while Escape and the back button stay with the project.', module = 'embedded-app'},
        {code = 'PLT-016', dimension = '2d', title = 'Record and replay', description = 'A small app that the test runs inside the project for two seconds while it records its input, which then plays back on the app that started again, with the last frame of both runs compared pixel by pixel.', module = 'embedded-replay'},
    },
}
