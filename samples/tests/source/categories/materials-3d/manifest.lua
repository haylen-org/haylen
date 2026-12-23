-- The tests of the category in menu order.
return {
    prefix = 'M3D',
    title = '3D materials',
    description = 'The standard material of 3D in detail: handles that share one material, its color, metal, roughness, glow and model, alpha masks on surfaces seen from both sides, the layers of a lit surface, and toons with the contours of their materials.',
    tests = {
        {code = 'M3D-001', dimension = '3d', title = 'Shared materials', description = 'A ball and a knot that draw with one material and a teapot with a material of its own, where a tap picks a material, an outline marks every solid that draws with it, and its color, metallic share, roughness, glow and model change on every solid that shares it at once.', module = 'shared-materials'},
        {code = 'M3D-002', dimension = '3d', title = 'Alpha masks and both sides', description = 'Two wooden screens of round holes that draw with one material, one with its front and one with its back toward the camera, with the alpha mode, the cutoff that sizes the holes in the screens and in their shadows, and both sides to set.', module = 'masks'},
        {code = 'M3D-003', dimension = '3d', title = 'Material layers', description = 'Eight objects on two shelves, a lacquered ball, a ball of car paint, a ball of tempered steel, a ball of brushed metal, a velvet cushion, a block of wax, a road sign and a paper shade, each with one layer over its material, the clear coat, the flakes, the thin film, the anisotropy, the sheen, the subsurface, the retroreflection or the diffuse transmission, which a tap turns off and on, under a lamp that the person drags behind the wax and a light beside the camera that the sign sends back.', module = 'material-layers'},
        {code = 'M3D-004', dimension = '3d', title = 'Toons and contours', description = 'A bear drawn in flat bands of light with a line of ink around every part, over its belly and around its nose as at its silhouette, and a hard-edged gift with a party hat whose lines close around their corners, with the paw to drag, the width of the line in meters or in points of the screen and the bands of the light to set.', module = 'contours'},
    },
}
