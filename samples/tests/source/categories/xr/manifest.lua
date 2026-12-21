-- The tests of the category in menu order.
return {
    prefix = 'XRS',
    title = 'XR',
    description = 'The runtimes of XR with the support of each mode, the sessions of the app with their states, views and spaces, and the runtime "inline" of every window.',
    tests = {
        {code = 'XRS-001', dimension = '2d', title = 'Sessions and the inline runtime', description = 'The support of every mode of XR, an inline session opened and closed with the states it goes through, and the one view that the runtime "inline" gives each frame, drawn from above with its field of view.', module = 'inline'},
    },
}
