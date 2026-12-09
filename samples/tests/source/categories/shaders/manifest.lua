-- The tests of the category in menu order.
return {
    prefix = 'SHD',
    title = 'Shaders',
    description = 'Custom fragment shaders compiled into ".shader" files: materials on sprites and text, uniforms from tweens and textures, post-processing chains, hot reload and a library of game shaders.',
    tests = {
        {code = 'SHD-001', dimension = '2d', title = 'Sprite materials', description = 'Dissolve, outline, hit flash, wave distortion, palette swap, hologram, pixelation and rainbow shaders on painted sprites.', module = 'materials'},
        {code = 'SHD-002', dimension = '2d', title = 'Uniforms with tweens', description = 'Shader values driven by tweens, yoyos, elastic curves and a timeline.', module = 'tweened-uniforms'},
        {code = 'SHD-003', dimension = '2d', title = 'Textures as uniforms', description = 'A material that reads a gradient and a pattern texture, including a live render target.', module = 'texture-uniforms'},
        {code = 'SHD-004', dimension = '2d', title = 'Post-processing chain', description = 'The built-in vignette followed by custom blur, color grading and tube screen passes over a canvas.', module = 'post-processing'},
        {code = 'SHD-005', dimension = '2d', title = 'Shaders on text', description = 'Rainbow, dissolve and flash materials on text drawn from its distance field.', module = 'text-shader'},
        {code = 'SHD-006', dimension = '2d', title = 'Hot reload', description = 'How a development run recompiles and reloads a shader while the app keeps running.', module = 'hot-reload'},
        {code = 'SHD-007', dimension = '2d', title = 'Shader load time', description = 'Every shader of the category loaded in the background and drawn at once, with the time of the files and of the first frame on the graphics API of the platform.', module = 'load-time'},
        {code = 'SHD-008', dimension = '2d', title = 'Shader library', description = 'Forty-five material shaders of games by category, from neon trails, lasers and shields to fire, frost, gold, glitches and shockwaves, with their numbers on sliders, each of which draws once on its target when the test opens.', module = 'library-browser'},
    },
}
