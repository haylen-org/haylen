-- The tests of the category in menu order.
return {
    prefix = 'LIT',
    title = 'Lighting',
    description = 'Lit canvases with ambient, point, spot and directional lights, shadows, normal maps, emission, masks and many lights at once.',
    content = {'animation-2d/puppet.json', 'animation-2d/puppet.png', 'animation-2d/puppet.skeleton2d', 'camera-2d/ground.png', 'camera-2d/hills.png', 'effects/campfire.png', 'particles-2d/library/textures/effects.json', 'particles-2d/library/textures/effects.png', 'particles-2d/props.png', 'tiled/tiles/props.png', 'tiled/tiles/terrain.png'},
    tests = {
        {code = 'LIT-001', dimension = '2d', title = 'Ambient light', description = 'The color a lit canvas starts from before any light, from noon to a dark cave.', module = 'ambient'},
        {code = 'LIT-002', dimension = '2d', title = 'Point lights', description = 'Colored point lights with their own radius and intensity, one on the cursor and more where you place them.', module = 'point-lights'},
        {code = 'LIT-003', dimension = '2d', title = 'Spot lights', description = 'Cones that aim at the cursor and sweep the room, with their inner and outer angles.', module = 'spot-lights'},
        {code = 'LIT-004', dimension = '2d', title = 'Directional light', description = 'A sun that covers the whole canvas from one direction and casts long shadows.', module = 'directional'},
        {code = 'LIT-005', dimension = '2d', title = 'Blend modes', description = 'Lights that add, subtract, mix or keep the maximum in the light map.', module = 'blend-modes'},
        {code = 'LIT-006', dimension = '2d', title = 'Intensity above 1', description = 'Lights brighter than the unlit colors in a floating-point light map.', module = 'hdr'},
        {code = 'LIT-007', dimension = '2d', title = 'Shadows', description = 'Occluders, the "none", "pcf5" and "pcf13" filters, shadow color and smoothness.', module = 'shadows'},
        {code = 'LIT-008', dimension = '2d', title = 'Physics and Tiled occluders', description = 'Shadows cast by falling physics crates and by the walls of a Tiled object layer.', module = 'occluders'},
        {code = 'LIT-009', dimension = '2d', title = 'Normal maps and specular', description = 'Bricks and studs with normal maps generated in Lua, lit by the angle of the light with highlights.', module = 'normal-maps'},
        {code = 'LIT-010', dimension = '2d', title = 'Unshaded and emissive', description = 'A night street with signs that keep their colors in the dark and windows and a neon sign that glow.', module = 'emission'},
        {code = 'LIT-011', dimension = '2d', title = 'Light masks and layers', description = 'Lights that reach only the draws whose mask and layer they select.', module = 'masks'},
        {code = 'LIT-012', dimension = '2d', title = 'Flicker', description = 'Wall torches and a campfire whose lights waver like flames, each with its own seed.', module = 'flicker'},
        {code = 'LIT-014', dimension = '2d', title = 'Lit render targets', description = 'Lit canvases drawn into render targets and shown as screens.', module = 'render-targets'},
        {code = 'LIT-016', dimension = '2d', title = 'Lights of nodes', description = 'A hero who carries a torch among walls and a turning gate, whose light and shadows follow their nodes.', module = 'torch'},
    },
}
