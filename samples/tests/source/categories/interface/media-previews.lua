-- Media previews: a list of files of the package whose tap shows each file with the view of its asset type, the image view for a picture and a vector image, the sound view for a song and a sound effect, the video view for a clip, the model view for a model of 3D, and the name of a file whose type has no view.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local MediaPreviews = haylen.class('MediaPreviews', Test)

MediaPreviews.code = [[
ui.list{id = 'files', items = files, onSelect = function(event)
    gui:set('preview', {file = event.item})
end}
ui.filePreview{id = 'preview', file = 'interface/images/island-map.png', grow = 1}
ui.imageView{image = 'sprites/vector/star.svg', onPixel = report}
ui.soundView{sound = 'audio/music/journey.ogg', bus = 'music', onSeek = report}
ui.videoView{video = 'video/clip.mp4', onFail = report}
ui.modelView3d{model = 'models-3d/cottage.glb', accessibilityLabel = 'Cottage'}
ui.on('event', report, {owner = self})  -- The views inside the preview report to every listener.]]

MediaPreviews.files = {
    {id = 'interface/images/island-map.png', text = 'Map of the island', caption = 'Picture'},
    {id = 'sprites/vector/star.svg', text = 'Star', caption = 'Vector image'},
    {id = 'audio/music/journey.ogg', text = 'Journey', caption = 'Song'},
    {id = 'audio/effects/chop.ogg', text = 'Chop', caption = 'Sound effect'},
    {id = 'video/clip.mp4', text = 'Clip', caption = 'Video'},
    {id = 'models-3d/cottage.glb', text = 'Cottage', caption = '3D model'},
    {id = 'tiled/maps/garden.tmj', text = 'Garden', caption = 'Map of tiles'},
}

function MediaPreviews:enter()
    self:frame{
        hint = 'Tap a file to preview it. Zoom a picture or a model with the wheel or two fingers, drag a model to turn it, play a sound or a video with its button and move its playhead on its track.',
        code = MediaPreviews.code,
        focus = 'files',
        content = {layout.columns{
            layout.section('Files', {width = layout.grown(360), ui.list{id = 'files', items = MediaPreviews.files, selected = MediaPreviews.files[1].id, onSelect = function(event)
                self:show(event.item)
            end}}),
            layout.section('Component "filePreview"', {grow = 1, align = 'stretch',
                ui.filePreview{id = 'preview', file = MediaPreviews.files[1].id, grow = 1, minHeight = 320},
            }),
        }},
    }
    -- The views inside the preview report to the listeners of every GUI, which the test reads for its status line.
    ui.on('event', function(event)
        self:report(event)
    end, {owner = self})
    self:status('The map of the island shows in the image view.')
end

function MediaPreviews:report(event)
    if event.name == 'play' then
        self:status(event.playing and 'The preview plays.' or 'The preview paused.')
    elseif event.name == 'seek' then
        self:status(string.format('The playhead moved to %.1f seconds.', event.time))
    elseif event.name == 'zoom' then
        self:status(string.format('The picture shows %.1f times its size.', event.zoom))
    elseif event.name == 'fail' then
        self:status('The video does not play here. ' .. event.message)
    end
end

-- Shows the file in the preview and names the view that shows it.
function MediaPreviews:show(file)
    self:set('files', {selected = file})
    self:set('preview', {file = file})
    for _, entry in ipairs(MediaPreviews.files) do
        if entry.id == file then
            self:status(string.format('%s, a file of the kind "%s", shows in the preview.', entry.text, entry.caption))
        end
    end
end

return MediaPreviews
