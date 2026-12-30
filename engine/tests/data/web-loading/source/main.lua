-- The app of the loading check of the web, whose page has the splash of the template, while `haylen engine test --target web` follows the percentage of the splash and the order in which the page downloads its logo, its runtime and its package. It names a feature of 3D, so its release downloads shaders before it starts, over which the bar goes on.
local log = require('haylen.log')
local scene = require('haylen.scene')

log.info('The loading check is ready.')
scene.push({})
