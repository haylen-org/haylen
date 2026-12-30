-- The links that opened the app, heard from its start, since the link that launched the app arrives before the test that shows it opens.
local events = require('haylen.events')
local haylen = require('haylen')

local openedLinks = {processMode = 'always', received = {}}

function openedLinks:start()
    events.on('linkOpened', function(link)
        openedLinks.record(link.url, 'the engine')
    end, {owner = self})
end

function openedLinks.record(url, source)
    local received = openedLinks.received
    received[#received + 1] = {url = url, source = source, frame = haylen.frameIndex()}
    if openedLinks.changed then
        openedLinks.changed()
    end
end

return openedLinks
