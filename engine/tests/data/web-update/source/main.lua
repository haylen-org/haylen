-- The app of the update check of the web, which `haylen engine test --target web` builds twice, the second time with "second" in the place of "first", and opens one build after the other in one browser that kept the files of the first one.
local log = require('haylen.log')
local scene = require('haylen.scene')

log.info('The app of the update check comes from the first build.')
scene.push({})
