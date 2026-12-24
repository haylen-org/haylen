-- The tests of the category in menu order.
return {
    prefix = 'SNP',
    title = 'Snapshots',
    description = 'The state of a simulation kept by the number of its step and taken back with "haylen.snapshots", the piece that rewinds, replays and corrects a game.',
    tests = {
        {code = 'SNP-001', dimension = '2d', title = 'Rewind', description = 'A hopper that gathers coins while every step of its last ten seconds is kept, a time line that takes it back to any of them and play that goes on from there, with the coins as a table of their own that rewinds along or stays behind.', module = 'rewind'},
    },
}
