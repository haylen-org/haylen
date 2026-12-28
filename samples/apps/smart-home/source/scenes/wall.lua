local assets = require('haylen.assets')
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Panel = require('panel')
local Speaker = require('speaker')

local Wall = haylen.class('Wall')

function Wall:load(context)
    assets.defineGroup('smart-home', {'icons/', 'images/'})
    context:preloadAsync('smart-home'):await()
    self.speaker = Speaker.load()
end

function Wall:enter()
    self.home = haylen.autoloads.house.home
    self.home.speaker.length = self.speaker.sound.duration
    self.panel = Panel.new(self, self.home)
    self.home.onNotice = function(text)
        ui.showMessage{text = text, owner = self}
    end
    events.on('windowResized', function() self.panel:layout() end, {owner = self})
    events.on('windowSafeAreaChanged', function() self.panel:layout() end, {owner = self})
    if haylen.platform == 'headless' then
        require('tour').start(self)
    end
end

function Wall:update()
    self.speaker:sync(self.home.speaker)
    self.panel:update(self.home.minute)
end

function Wall:exit()
    self.home.onNotice = nil
    self.panel:close()
    self.speaker:close()
end

return Wall
