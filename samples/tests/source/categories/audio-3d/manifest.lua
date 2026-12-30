-- The tests of the category in menu order.
return {
    prefix = 'S3D',
    title = '3D audio',
    description = 'Voices placed in a 3D world that the listener of the camera hears by their distance, side and motion.',
    content = {'audio/ambient/', 'audio/effects/', 'audio/generated/', 'audio/music/', 'audio/ui/'},
    tests = {
        {code = 'S3D-001', dimension = '3d', title = 'Circling voice', description = 'A small speaker that flies around the head of a listener at the height of the ears, whose left and right ear gains swing as it passes each side, with the radius and the speed of the circle and a ring that turns the head, which the swing follows, and the azimuth, the pan and the gain of each ear.', module = 'circling'},
        {code = 'S3D-002', dimension = '3d', title = 'Distance falloff', description = 'A speaker on a stand that the person drags down a track marked every 5 meters in front of a listener, with the fade model, the reference distance, the maximum distance and the rolloff of the world, and a chart of the gain by distance with the speaker on its curve.', module = 'distance'},
        {code = 'S3D-003', dimension = '3d', title = 'Sound cone', description = 'A speaker that plays toward the front while a listener walks around it or stands where the person drags it, with the inner angle, the outer angle and the outer gain of its cone, dots on the floor that draw the gain of every direction, and the angle of the listener from the axis.', module = 'cone'},
        {code = 'S3D-004', dimension = '3d', title = 'Doppler effect', description = 'A car that hums down a road past a listener at the roadside, whose pitch rises while it comes and falls once it passes, with the speed of the car, a listener that the person drags closer to the road or away from it or the ears of the camera, and a chart of the pitch of the last seconds with the speed of sound.', module = 'doppler'},
        {code = 'S3D-005', dimension = '3d', title = 'Walls and rooms', description = 'A speaker that plays in a hall behind a wall while a listener walks along a path in front of it or stands where the person drags it, muffled by the share of the rays from the listener that the wall blocks, with the strengths and the smoothing of the occlusion and a zone of the hall that routes the music to a bus of early reflections and reverb.', module = 'occlusion'},
    },
}
