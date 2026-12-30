-- The tests of the category in menu order.
return {
    prefix = 'SNP',
    title = 'Snapshots',
    description = 'The state of a simulation kept by the number of its step and taken back with "haylen.snapshots", the piece that rewinds, replays and corrects a game.',
    content = {'camera-2d/clouds.png', 'camera-2d/ground.png', 'camera-2d/hills.png', 'input/touch-button-pressed.svg', 'input/touch-button.svg', 'input/touch-stick-base.svg', 'input/touch-stick-knob.svg', 'sprites/sheets/walker.png', 'text/fonts/lilita-one-regular.ttf'},
    tests = {
        {code = 'SNP-001', dimension = '2d', title = 'Rewind', description = 'A hopper that gathers coins while every step of its last ten seconds is kept, a time line that takes it back to any of them and play that goes on from there, with the coins as a table of their own that rewinds along or stays behind.', module = 'rewind'},
    },
}
