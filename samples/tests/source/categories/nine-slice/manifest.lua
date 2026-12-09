-- The tests of the category in menu order.
return {
    prefix = 'NSL',
    title = 'Nine-slice',
    description = 'Frames cut into nine regions that stretch or tile, from borders or pieces, scaled, tinted, in UI themes and resized by hand.',
    tests = {
        {code = 'NSL-001', dimension = '2d', title = 'Stretch and tile', description = 'One framed image cut by borders, with its edges and center stretched or repeated.', module = 'stretch-tile'},
        {code = 'NSL-002', dimension = '2d', title = 'Nine pieces', description = 'A frame made of nine separate regions of a sheet instead of borders.', module = 'pieces'},
        {code = 'NSL-003', dimension = '2d', title = 'Scale and tint', description = 'The same frame with its borders scaled and its colors tinted.', module = 'scale-tint'},
        {code = 'NSL-004', dimension = '2d', title = 'UI theme surfaces', description = 'Panels, buttons, sliders and progress bars drawn with nine-slice theme surfaces, colorized by each component.', module = 'theme-surfaces'},
        {code = 'NSL-005', dimension = '2d', title = 'Resizable panel', description = 'A panel dragged and resized by its edges and corners with the mouse, a finger or a gamepad.', module = 'resizable'},
        {code = 'NSL-006', dimension = '2d', title = 'Slices of trimmed atlas frames', description = 'A nine-slice of an atlas on a frame the packer trimmed, which must read the same pixels as the frame.', module = 'trimmed-slices'},
        {code = 'NSL-007', dimension = '2d', title = 'Edge cases', description = 'Frames that draw at fractional places and scales with linear filtering, tile off their grid, shrink below their borders and come from the same frame painted at a higher resolution.', module = 'edge-cases'},
    },
}
