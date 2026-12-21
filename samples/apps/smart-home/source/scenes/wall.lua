local assets = require('haylen.assets')
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Home = require('home')
local Panel = require('panel')
local Speaker = require('speaker')
local Views = require('views')

local Wall = haylen.class('Wall')

function Wall:load(context)
    assets.defineGroup('smart-home', {'icons/'})
    context:preloadAsync('smart-home'):await()
    local artwork, reason = assets.loadAsync('images/penthouse.webp', 'texture', {filter = 'linear', mipmaps = true}):await()
    self.artwork = assert(artwork, reason)
    self.icons = Panel.loadIcons()
    self.speaker = Speaker.load()
end

function Wall:enter()
    self.home = Home.new()
    self.home.speaker.length = self.speaker.sound.duration
    self.views = Views.new()
    self.panel = Panel.new(self, self.home, self.icons, self.artwork)
    self.home.onNotice = function(text)
        ui.showMessage{style = 'banner', text = text, tone = 'information', indicator = 'icon', owner = self}
    end
    events.on('windowResized', function() self.panel:layout() end, {owner = self})
    events.on('windowSafeAreaChanged', function() self.panel:layout() end, {owner = self})
    if haylen.platform == 'headless' then
        require('tour').start(self)
    end
end

function Wall:update(dt)
    self.home:update(dt)
    self.speaker:sync(self.home.speaker)
    self.panel:update(self.home.minute)
end

function Wall:render()
    local selected = self.panel.tabs.selected
    if selected == 'overview' or selected == 'climate' then
        self.views:drawDial(self.home.climate)
    end
    if selected == 'overview' then
        self.views:drawWeek(self.home, self.panel.tabs.current.top.day)
        self.views:drawSun(self.home.minute)
    elseif selected == 'energy' then
        self.views:drawEnergy(self.home)
    end
end

function Wall:exit()
    self.panel:close()
    self.views:close()
    self.speaker:close()
end

return Wall
