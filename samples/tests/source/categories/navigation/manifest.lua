-- The tests of the category in menu order.
return {
    prefix = 'NAV',
    title = 'Navigation and senses',
    description = 'Agents that fly and swim through the open space of a world, and guards that see and hear what physics lets them.',
    tests = {
        {code = 'NAV-001', title = 'Flying and swimming', description = 'A bird and a fish find their way through a navigation volume, the bird over a ridge and under a floating rock, the fish only through the water, seen from the side.', module = 'flight'},
        {code = 'NAV-002', title = 'Sight and hearing', description = 'Guards that see the thief in their cones past the walls, hear the noise of a run, search where they lost it and forget it in time.', module = 'senses'},
    },
}
