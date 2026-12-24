-- The tests of the category in menu order.
return {
    prefix = 'CAM',
    title = 'Camera',
    description = 'The 2D camera following, framing, shaking, turning and splitting the view, with parallax, pixel snap, picking, debug drawing, zones, rails and pixel canvases.',
    tests = {
        {code = 'CAM-001', dimension = '2d', title = 'Dead zone and drag margins', description = 'Following a walker that moves freely inside a dead zone or inside drag margins.', module = 'follow'},
        {code = 'CAM-002', dimension = '2d', title = 'Smoothing and look-ahead', description = 'Position smoothing and a view that leads the walker by its velocity.', module = 'smoothing'},
        {code = 'CAM-003', dimension = '2d', title = 'Limits', description = 'A view that stays inside limits, stopping at them or easing into them.', module = 'limits'},
        {code = 'CAM-004', dimension = '2d', title = 'Zoom', description = 'Zoom around the pointer with the wheel, a pinch, keys or triggers, within limits.', module = 'zoom'},
        {code = 'CAM-005', dimension = '2d', title = 'Framing several targets', description = 'A camera that keeps three walkers in view, zooming out as they spread.', module = 'framing'},
        {code = 'CAM-006', dimension = '2d', title = 'Shake', description = 'Trauma shake in every direction and directional recoil.', module = 'shake'},
        {code = 'CAM-007', dimension = '2d', title = 'Rotation', description = 'A view that turns smoothly, or stays upright while its camera turns.', module = 'rotation'},
        {code = 'CAM-008', dimension = '2d', title = 'Split screen', description = 'Two walkers, each with a camera in its own half of the play area.', module = 'split-screen'},
        {code = 'CAM-009', dimension = '2d', title = 'Minimap', description = 'A second camera in a corner viewport whose visibility mask draws a flat map of the island and leaves the painted ground and the props out.', module = 'minimap'},
        {code = 'CAM-010', dimension = '2d', title = 'Blending cameras', description = 'Smooth cuts between a walker camera and a landmark camera.', module = 'blend'},
        {code = 'CAM-011', dimension = '2d', title = 'Parallax layers', description = 'Mountains, hills, clouds, the ground and grass scrolling at their own rates.', module = 'parallax'},
        {code = 'CAM-012', dimension = '2d', title = 'Pixel snap', description = 'Pixel art with and without snapping the view to whole pixels.', module = 'pixel-snap'},
        {code = 'CAM-013', dimension = '2d', title = 'Screen to world', description = 'Picking the props of a clearing under the pointer in a zoomed and rotated view.', module = 'picking'},
        {code = 'CAM-014', dimension = '2d', title = 'Debug drawing', description = 'The view, the limits and the drag box drawn from a zoomed-out camera, with the axes of the world over the canvas of each camera.', module = 'debug'},
        {code = 'CAM-015', dimension = '2d', title = 'Zones and rails', description = 'A camera rig that takes the limits, zoom and offset of the zone the walker is in, and a toggle that picks a rig that follows along a rail instead.', module = 'zones'},
        {code = 'CAM-016', dimension = '2d', title = 'Pixel canvas', description = 'A low-resolution canvas scaled up that scrolls in whole pixels or smoothly by the part of a pixel.', module = 'pixel-canvas'},
    },
}
