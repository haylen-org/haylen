-- The tests of the category in menu order.
return {
    prefix = 'G3D',
    title = '3D graphics',
    description = 'Render worlds of meshes and lights drawn through 3D cameras into views among the canvases of 2D.',
    tests = {
        {code = 'G3D-001', title = 'Render worlds', description = 'A ring of turning cubes in opaque, masked and blended materials, moved from a float buffer in one call, with the instances that the camera draws, those it skips and the draw calls of the frame.', module = 'render-worlds'},
        {code = 'G3D-002', title = 'Lights', description = 'Rows of plastic and gold spheres from smooth to rough, lit by a sun, a sky over the ground, a circling lamp and a sweeping spot, alone or together, through each curve of tone mapping, with the lights that the view takes and those it cuts.', module = 'lights'},
        {code = 'G3D-003', title = 'Material textures', description = 'A panel of tiles whose normal texture bevels each tile, whose metallic and roughness texture polishes the tiles and roughens the grout, whose occlusion texture darkens the grout and whose emissive texture lights a strip, under a circling lamp, with each texture on or off.', module = 'material-textures'},
        {code = 'G3D-004', title = 'Shadows', description = 'Spheres and boxes on a floor casting the shadows of a sun that circles the sky through one to four cascades, of a sweeping spot light and of a circling lamp, with a glass box that casts none, and the tiles of the shadow atlas that the frame drew.', module = 'shadows'},
        {code = 'G3D-005', title = 'First-person view', description = 'A tool held in front of a camera that walks up to a wall, drawn by a camera with a field of view of its own that clears only the depth, so it never sinks into the wall, or drawn with the world, where it does.', module = 'first-person'},
        {code = 'G3D-006', title = 'Stereo view', description = 'A row of pillars and a turning box seen with two eyes that meet at the box, laid out side by side, top and bottom, in red and cyan, in alternate columns or in alternate rows, with either eye first.', module = 'stereo'},
        {code = 'G3D-007', title = 'Logarithmic depth', description = 'Pairs of panels half a meter apart from 50 meters to 50 kilometers away, seen from a camera whose near plane lies a centimeter in front of it, whose depth spreads by the logarithm of the distance or runs as standard depth.', module = 'logarithmic-depth'},
        {code = 'G3D-008', title = 'Ambient occlusion', description = 'A corner of a room with boxes, a stack and spheres on its floor under the sky, whose ambient light darkens in the creases, under the spheres and between the boxes with the ambient occlusion of the camera, at three radii, or stays flat without it.', module = 'ambient-occlusion'},
        {code = 'G3D-009', title = 'Rectangle lights', description = 'A glowing panel that swings above a floor of three strips, rough, polished and in between, and a copper sphere, whose highlights keep the shape of the panel on the polished strip and soften into a broad glow on the rough one, with the panel wide, square or a narrow tube.', module = 'rectangle-lights'},
        {code = 'G3D-010', title = 'Tone mapping and grading', description = 'Glowing panels from a quarter of white to 32 times white next to colored spheres under a sun, through each curve of tone mapping and look of AgX, through gradings of a warm lamp, a cool shade, a bleached look and a film look, and with a manual or an automatic exposure.', module = 'tone-mapping'},
    },
}
