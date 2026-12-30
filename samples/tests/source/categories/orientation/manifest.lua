-- The tests of the category in menu order.
return {
    prefix = 'ORI',
    title = 'Orientation',
    description = 'The orientation of the screen with its events and its lock, a layout that adapts to the shape of the screen, the scaling of the design resolution, and folds and dual screens.',
    content = {'interface/icons/sword.png', 'interface/images/', 'interface/themes/fantasy/icons/'},
    tests = {
        {code = 'ORI-001', dimension = '2d', title = 'Orientation and its event', description = 'The orientation of the screen, the size of the window and the events that announce every turn.', module = 'current'},
        {code = 'ORI-002', dimension = '2d', title = 'Locking the orientation', description = 'Locking the screen in portrait, in landscape or letting it turn, a map that holds landscape over that lock while it shows, and where each platform allows it.', module = 'lock'},
        {code = 'ORI-003', dimension = '2d', title = 'Adaptive layout', description = 'A screen that stacks its parts in portrait and places them side by side in landscape.', module = 'adaptive'},
        {code = 'ORI-004', dimension = '2d', title = 'Design resolution and scaling', description = 'How "fit", "fill", "stretch", "expand", "pixelPerfect", "fitWidth" and "none" map the design resolution onto screens of every shape.', module = 'scaling'},
        {code = 'ORI-005', dimension = '2d', title = 'Folds and dual screens', description = 'A map and its instruments laid out around the fold of a book, a tabletop, a fold opened flat or the hinge of a dual screen.', module = 'fold'},
    },
}
