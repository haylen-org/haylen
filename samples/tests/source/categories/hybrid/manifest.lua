-- The tests of the category in menu order.
return {
    prefix = 'HYB',
    title = '2D and 3D together',
    description = 'Scenes that mix the 2D and the 3D renderers, interfaces over 3D views and 3D views inside interfaces.',
    content = {'animation-3d/buddy.glb', 'models-3d/cottage.glb', 'models-3d/crane.glb', 'models-3d/windmill.glb', 'sprites/images/tree.png'},
    tests = {
        {code = 'HYB-001', dimension = 'both', title = 'HUD over a 3D view', description = 'A village in 3D with coins to collect under a counter of the UI and a compass and a minimap of the 2D renderer.', module = 'hud-over-view'},
        {code = 'HYB-002', dimension = 'both', title = 'Labels that follow the world', description = 'Name plates of the 2D renderer over points of a 3D village, which shrink with distance, hide behind buildings and point the way when out of sight.', module = 'world-labels'},
        {code = 'HYB-003', dimension = 'both', title = '3D view inside an interface', description = 'A model drawn into a render target that a card of the 2D renderer and an image of the UI both show.', module = 'view-in-interface', world = true},
        {code = 'HYB-004', dimension = 'both', title = 'Order of 2D and 3D canvases', description = 'A sky and leaves of 2D and two views of 3D that reach the screen by the order the person gives each.', module = 'canvas-order'},
        {code = 'HYB-005', dimension = 'both', title = '2D game on a 3D screen', description = 'An arcade cabinet whose screen and lit sign show canvases of the 2D renderer, with a game that the person plays on it.', module = 'arcade-screen'},
        {code = 'HYB-006', dimension = 'both', title = 'Models as sprites', description = 'Buddies of a glTF model that a model atlas draws into the cells of its page, walking laps as sprites in the lanes of a track on a 2D board.', module = 'model-atlas'},
    },
}
