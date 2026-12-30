-- The tests of the category in menu order.
return {
    prefix = 'SHD',
    title = 'Shaders',
    description = 'Custom fragment shaders compiled into ".shader" files: materials on sprites and text, uniforms from tweens and textures, post-processing chains, hot reload, a simulation in fragment programs and a sort in compute programs.',
    content = {'camera-2d/clouds.png', 'camera-2d/grass.png', 'camera-2d/ground.png', 'camera-2d/hills.png', 'camera-2d/mountains.png', 'effects/moon.png', 'effects/sun.png', 'events/bat.png', 'events/dragon.png', 'lighting-2d/scenery.json', 'lighting-2d/scenery.png', 'particles-2d/library/textures/', 'particles-2d/props.json', 'particles-2d/props.png', 'physics-2d/coin.png', 'physics-2d/crate.png', 'physics-2d/flag.png', 'sprites/images/hero.png', 'sprites/images/tree.png', 'sprites/sheets/walker.png', 'text/fonts/lilita-one-regular.ttf', 'tiled/tiles/props.png', 'tiled/tiles/terrain.png'},
    tests = {
        {code = 'SHD-001', dimension = '2d', title = 'Sprite materials', description = 'Dissolve, outline, hit flash, wave distortion, palette swap, hologram, pixelation and rainbow shaders on painted sprites.', module = 'materials'},
        {code = 'SHD-002', dimension = '2d', title = 'Uniforms with tweens', description = 'Shader values driven by tweens, ping-pong loops, elastic curves and a timeline.', module = 'tweened-uniforms'},
        {code = 'SHD-003', dimension = '2d', title = 'Textures as uniforms', description = 'A material that reads a gradient and a pattern texture, including a live render target.', module = 'texture-uniforms'},
        {code = 'SHD-004', dimension = '2d', title = 'Post-processing chain', description = 'The built-in vignette followed by custom blur, color grading and tube screen passes over a canvas.', module = 'post-processing'},
        {code = 'SHD-005', dimension = '2d', title = 'Shaders on text', description = 'Rainbow, dissolve and flash materials on text drawn from its distance field.', module = 'text-shader'},
        {code = 'SHD-006', dimension = '2d', title = 'Hot reload', description = 'How a development run recompiles and reloads a shader while the app keeps running.', module = 'hot-reload'},
        {code = 'SHD-007', dimension = '2d', title = 'Shader load time', description = 'Every shader of the category loaded in the background and drawn at once, with the time of the files and of the first frame on the graphics API of the platform.', module = 'load-time'},
        {code = 'SHD-009', dimension = '2d', title = 'Simulation by textures', description = 'Water whose height and velocity live in two float textures that fragment programs step, with both states shown beside the pool, on every graphics API that draws into float textures.', module = 'texture-simulation'},
        {code = 'SHD-010', dimension = '2d', title = 'Sorting on the GPU', description = 'Sixteen thousand tiles with random colors that a sort of the GPU puts in order, by the radix, the bitonic and the counting method in turn, beside the board before the sort.', module = 'gpu-sorting'},
    },
}
