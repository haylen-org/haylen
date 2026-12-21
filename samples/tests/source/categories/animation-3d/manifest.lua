-- The tests of the category in menu order.
return {
    prefix = 'A3D',
    title = '3D animation',
    description = 'Characters and models that clips, animators, skeletons, skins, morph targets and bone attachments move in 3D.',
    tests = {
        {code = 'A3D-001', dimension = '3d', title = 'Clips and players', description = 'A jelly cube that hops around lily pads by one clip of position, turn, squash, glow, mood and landing tracks made in Lua, played forward, backward, in a loop, once or back and forth, with the interpolation, the speed and the time set live and the pads dragged.', module = 'clips-players'},
        {code = 'A3D-002', dimension = '3d', title = 'Clip editing', description = 'A paper plane on a figure eight baked at 60 keys a second next to the same clip trimmed, joined with a loop, resampled, optimized, compressed or made additive and added by a weight over its reference pose, with the keys of each curve, its memory and its gap from the original.', module = 'clip-editing'},
        {code = 'A3D-003', dimension = '3d', title = 'Skins on the CPU', description = 'A character of a glTF file that plays its clips while the person twists and bends its forearm and moves a ball its head follows, bent by blended matrices next to dual quaternions, with its bones through the skin.', module = 'skinning'},
        {code = 'A3D-004', dimension = '3d', title = 'Morph targets', description = 'A blob whose jaw, smile, cheeks and squash are morph targets made in Lua, weighed by the person from below zero to past one, wobbled by a poke and played in turn by a talk clip, with the targets that the face expressions find.', module = 'morph-targets'},
        {code = 'A3D-005', dimension = '3d', title = 'Animators', description = 'Toy robots made of 3D nodes whose animator components play clips made in Lua on their head, arms, body and antenna by name, with the glow of the bulb read from a track and flashed by beep events, each robot picked by a tap and set, and cloned into robots that go on from its time.', module = 'animators'},
        {code = 'A3D-006', dimension = '3d', title = 'Bone attachments', description = 'A wooden puppet whose skeleton is made in Lua and played by an animator, with every limb a rigid node that a bone attachment places at its bone, a flag that the person hands to another bone, lifts and turns by its offset, and a wave of the left hand that an additive layer fades in over any clip, next to the bones that the animator reports.', module = 'bone-attachments'},
        {code = 'A3D-007', dimension = '3d', title = 'Crowds', description = 'A plaza of characters of one skin that a pose batch poses on the job system in one call, each looping a clip at its own time and speed, drawn as rigid pieces that follow the palettes of the batch, with the count, the clip and the spread of the speeds set live and the crowd stepped in time or scattered.', module = 'crowds'},
    },
}
