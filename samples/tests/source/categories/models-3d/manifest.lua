-- The tests of the category in menu order.
return {
    prefix = 'MDL',
    title = '3D models',
    description = 'The glTF files of an app read into 3D scenes with their meshes, materials, textures, cameras, lights, animations, behavior graphs and videos.',
    content = {'animation-3d/blob.glb', 'audio/music/lively-loop.mp3', 'audio/ui/confirm.ogg', 'camera-2d/ground.png', 'camera-2d/hills.png', 'lighting-2d/scenery.json', 'lighting-2d/scenery.png', 'particles-2d/library/textures/effects.json', 'particles-2d/library/textures/effects.png', 'tiled/tiles/props.png', 'video/clip.mp4'},
    tests = {
        {code = 'MDL-001', dimension = '3d', title = 'Model files', description = 'One model as a single GLB file and as a .gltf file with its buffer and picture beside it, read on the frame thread or in the background.', module = 'model-files'},
        {code = 'MDL-002', dimension = '3d', title = 'Materials', description = 'A grid of spheres whose materials of the file run from plastic to metal and from smooth to rough, under a lamp the person moves.', module = 'materials'},
        {code = 'MDL-003', dimension = '3d', title = 'Textures and samplers', description = 'The filters and wraps of the samplers of a file, and a WebP picture with a PNG picture for readers without WebP.', module = 'textures'},
        {code = 'MDL-004', dimension = '3d', title = 'Cameras and lights', description = 'A campsite that brings its own cameras in perspective and orthographic and its own point, spot and directional lights.', module = 'cameras-lights'},
        {code = 'MDL-005', dimension = '3d', title = 'Node hierarchy', description = 'A crane whose parts hang from each other, so turning one part turns every part under it.', module = 'node-hierarchy'},
        {code = 'MDL-006', dimension = '3d', title = 'Animations', description = 'The animations of a file played on its nodes with linear, cubic spline and step keys, at any speed and loop.', module = 'animations'},
        {code = 'MDL-007', dimension = '3d', title = 'Broken files', description = 'Files that the reader refuses, each with the sentence that names the file and what is wrong.', module = 'broken-files'},
        {code = 'MDL-008', dimension = '3d', title = 'Model assets', description = 'Models loaded as assets in the background and placed in trees of nodes: a cottage compressed with Draco, a face moved through its morph targets and a campsite that brings its lights.', module = 'model-assets'},
        {code = 'MDL-009', dimension = '3d', title = 'Gaussian splats', description = 'The cottage as triangles and as a cloud of twenty thousand gaussian splats of a compressed file, which a ball moves through.', module = 'gaussian-splats'},
        {code = 'MDL-010', dimension = '3d', title = 'Behavior graphs', description = 'Two cottages whose file brings a program of its own, which opens the door that the person presses, lights the lamp, turns the vane and rings a bell that only the app knows, each copy on its own.', module = 'behavior-graphs'},
        {code = 'MDL-011', dimension = '3d', title = 'Videos', description = 'A television that plays the video of its file by itself, and a theater whose picture runs and goes back with the crank that the person turns.', module = 'videos', platforms = {'macos', 'windows', 'linux', 'ios', 'tvos', 'android', 'web'}, unsupported = {headless = 'The headless platform decodes no video files.'}},
        {code = 'MDL-012', dimension = '3d', title = 'Procedural textures', description = 'Three boards of marble, terrazzo and glazed tiles whose file holds no picture, only the graphs that paint them as sharp as the person asks.', module = 'procedural-textures'},
        {code = 'MDL-013', dimension = '3d', title = 'Sounds', description = 'Two music chests whose file brings the song and the way the lid muffles it, so each one sounds from its place and turns clear as it opens.', module = 'sounds'},
        {code = 'MDL-014', dimension = '3d', title = 'Streamed detail', description = 'A walk between four vases that start as rough shapes with a blurred glaze and gain their detail from the file as the visitor comes near, within a budget of memory that the person sets.', module = 'streamed-detail', world = true},
    },
}
