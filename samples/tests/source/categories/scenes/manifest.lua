-- The tests of the category in menu order.
return {
    prefix = 'SCN',
    title = 'Scenes and transitions',
    description = 'The scene stack with every transition effect, custom effects, loading with progress and errors, every hook, transparent overlays and a scene of 3D.',
    content = {'camera-2d/clouds.png', 'camera-2d/grass.png', 'camera-2d/ground.png', 'camera-2d/hills.png', 'camera-2d/mountains.png', 'effects/moon.png', 'effects/sun.png', 'lighting-2d/scenery.json', 'lighting-2d/scenery.png', 'models-3d/cottage.glb', 'models-3d/windmill.glb', 'particles-2d/library/textures/', 'particles-2d/props.json', 'particles-2d/props.png', 'sprites/images/tree.png', 'sprites/sheets/walker.png', 'text/fonts/lilita-one-regular.ttf', 'tiled/tiles/props.png', 'tiled/tiles/terrain.png'},
    tests = {
        {code = 'SCN-001', dimension = '2d', title = 'Transition gallery', description = 'Every built-in effect, with pickers for the direction, the easing, the duration and the color, and bars that the app adds as an effect with a name.', module = 'transitions'},
        {code = 'SCN-002', dimension = '2d', title = 'Custom effect', description = 'A transition effect written in Lua that draws both scenes itself.', module = 'custom-effect'},
        {code = 'SCN-003', dimension = '2d', title = 'Loading and errors', description = 'A fade as the loading screen, a custom loading view with progress, preloading and a failing load routed by a listener of "sceneLoadFailed".', module = 'loading'},
        {code = 'SCN-004', dimension = '2d', title = 'Stack and hooks', description = 'Push, pop, replace and "popTo" with the stack and every scene hook, from "load" to "unload", shown on screen.', module = 'stack'},
        {code = 'SCN-005', dimension = '2d', title = 'Transparent overlays', description = 'Overlay scenes that let the scenes below keep rendering while only the top one updates.', module = 'overlays'},
        {code = 'SCN-008', dimension = '3d', title = 'Scene of 3D', description = 'A scene of 3D that loads a windmill and a cottage in "load" behind a loading view, turns the sails while it is on top, stops them under a scene that covers it and ends its world as it unloads.', module = 'scene-3d'},
    },
}
