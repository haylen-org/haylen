local scene = require('haylen.scene')

local Style = require('style')

Style.registerTheme()
scene.push(require('scenes.cockpit')())
