-- Links with the scheme of the plugin open the app. The engine publishes each one as `linkOpened` on every platform, on the web once the web module of the plugin hands it over with `context.openLink`, and the native part of the plugin sends each one as `urlOpened`, retained, so the link that launched the app and the links that arrived while this test was closed wait for its listener.
local events = require('haylen.events')
local haylen = require('haylen')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local Urls = haylen.class('Urls', DemoTest)

Urls.code = [[
events.on('linkOpened', function(link) print(link.url) end, {owner = self})
demo.on('urlOpened', function(link)
  print(link.url)  -- Such as "haylendemo://hello".
end)]]

-- The links outlive the scene, because a retained event reaches only the listener that connects first and the link that launched the app may arrive before the scene enters.
Urls.received = {}
Urls.shown = nil

-- How to open a link of the scheme on each platform, from a terminal of the computer or from the page.
Urls.ways = {
    ios = {'Run this in a terminal of the computer that runs the simulator.', 'xcrun simctl openurl booted %s://hello'},
    tvos = {'Run this in a terminal of the computer that runs the simulator.', 'xcrun simctl openurl booted %s://hello'},
    macos = {'Run this in a terminal.', 'open %s://hello'},
    android = {'Run this in a terminal of the computer that the device is connected to.', 'adb shell am start -a android.intent.action.VIEW -d %s://hello'},
    windows = {'Run this in a command prompt once "haylen app run --target windows" registered the scheme.', 'start "" %s://hello'},
    linux = {'Run this in a terminal once "haylen app run --target linux" registered the scheme.', 'xdg-open %s://hello'},
    web = {'Add this to the end of the address of this page and press Enter.', '#hello'},
}

function Urls:enter()
    local scheme = demo.parameters().urlScheme
    local way = Urls.ways[haylen.platform] or {'This platform receives no links of the plugin.', ''}
    self:frame{
        hint = 'Open a link with the scheme of the plugin while the app runs, or to launch it.',
        checksTitle = 'Opened links',
        controls = {
            ui.label{text = string.format('The plugin declares "%s://" in "CFBundleURLTypes" on Apple platforms, in an intent filter of the link activity on Android, in the registry of Windows and in the desktop entry of Linux. The web stands in with the hash of the page address.', scheme), color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.card{grow = 1, align = 'stretch', gap = 16, justify = 'center',
                ui.icon{image = 'plugins/link.svg', size = 112, color = 'accentText', align = 'center'},
                ui.label{text = 'To try it', font = 'heading', textAlign = 'center', align = 'stretch'},
                ui.label{text = way[1], color = 'textMuted', textAlign = 'center', align = 'stretch'},
                ui.label{text = string.format(way[2], scheme), font = 'monospace', color = 'accentText', textAlign = 'center', align = 'stretch'},
            },
        },
    }
    Urls.shown = self
    self:showLinks()
    if not self.native then
        return
    end

    self.connection = demo.on('urlOpened', function(payload)
        Urls.record(payload.url, 'the native part')
    end)
end

function Urls.record(url, source)
    local received = Urls.received
    received[#received + 1] = {url = url, source = source, frame = haylen.frameIndex()}
    if Urls.shown then
        Urls.shown:showLinks()
    end
end

function Urls:exit()
    Urls.shown = nil
    if self.connection then
        self.connection:disconnect()
    end
    Urls.super.exit(self)
end

function Urls:showLinks()
    local received = Urls.received
    if #received == 0 then
        self.results:set('opened', 'waiting', 'A link opens the app', 'No link has opened the app yet.')
        return
    end
    local arrivals = {}
    for _, entry in ipairs(received) do
        arrivals[entry.source] = (arrivals[entry.source] or 0) + 1
    end
    self.results:set('opened', 'pass', 'A link opens the app', string.format('The engine published %d as "linkOpened" and the native part sent %d as "urlOpened". The count starts when this test opens for the first time.', arrivals['the engine'] or 0, arrivals['the native part'] or 0))
    for index, entry in ipairs(received) do
        self.results:set(index, 'info', string.format('Arrival %d', index), string.format('The link "%s" came from %s at frame %d.', entry.url, entry.source, entry.frame))
    end
end

events.on('linkOpened', function(link)
    Urls.record(link.url, 'the engine')
end)

return Urls
