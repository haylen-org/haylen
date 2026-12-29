-- The simulated camera and microphone of an SDK: the native part pushes the frames of the camera into the video stream "camera", whose texture the UI shows, takes photos as JPEG bytes, which become a texture, and pushes the samples of the microphone into the audio stream "microphone" with its level. Swift captures them with AVFoundation, Kotlin with Camera2 and "AudioRecord" and JavaScript with "getUserMedia", once the person allowed them: Swift asks AVFoundation and JavaScript asks the browser when they start, and on Android the Lua API first opens the screen of the plugin whose Activity Result contract shows the permission dialog.
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local haylen = require('haylen')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local Camera = haylen.class('Camera', DemoTest)

Camera.code = [[
local started, message = demo.startCamera()  -- Or 'front', which a device may lack.
ui.setImage('@native-camera', demo.cameraStream().texture)
local photo = demo.takePhotoAsync():await()
local texture = graphics.newTexture(photo.jpeg)
demo.startMicrophone()]]

Camera.framesToPass = 30
Camera.cameraName = 'The frames of the camera reach the texture'
Camera.frontName = 'The frames of the front camera reach the texture'
Camera.photoName = 'A photo arrives as JPEG bytes'
Camera.microphoneName = 'The microphone fills its stream and reports its level'
Camera.viewfinder = '@native-camera'
Camera.snapshot = '@native-photo'
Camera.buttons = {camera = 'the camera', front = 'the front camera'}

function Camera:enter()
    self.samples = collections.newFloatBuffer(1024)
    self:frame{
        hint = 'Start the camera, take a photo and start the microphone, then speak.',
        focus = 'camera',
        checksEmpty = 'Start the camera or the microphone to check them.',
        controls = {
            ui.button{id = 'camera', text = 'Start the camera', variant = 'primary', onClick = function() self:toggleCamera(nil) end},
            ui.button{id = 'front', text = 'Start the front camera', onClick = function() self:toggleCamera('front') end},
            ui.button{id = 'photo', text = 'Take a photo', enabled = false, onClick = function() self:takePhoto() end},
            ui.button{id = 'microphone', text = 'Start the microphone', onClick = function() self:toggleMicrophone() end},
            ui.label{text = 'AVFoundation on iOS, iPadOS, Mac Catalyst and macOS, Camera2 and "AudioRecord" on Android, and "getUserMedia" on the web. The system asks the person for the camera and the microphone the first time, on Android through a screen of the plugin. A device without a front camera, such as a Mac, tells so in the checks.', color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.row{grow = 1, gap = 16, align = 'stretch',
                ui.card{grow = 2, align = 'stretch', gap = 12,
                    ui.label{text = 'Viewfinder', font = 'heading'},
                    ui.stack{grow = 1, align = 'stretch',
                        DemoTest.placeholder('cameraOff', 'plugins/camera.svg', 'The camera is off.'),
                        ui.image{id = 'cameraFrame', radius = 16, align = 'stretch', visible = false},
                    },
                },
                ui.card{grow = 1, align = 'stretch', gap = 12,
                    ui.label{text = 'Last photo', font = 'heading'},
                    ui.stack{grow = 1, align = 'stretch',
                        DemoTest.placeholder('noPhoto', 'plugins/camera.svg', 'No photo yet.'),
                        ui.image{id = 'photoFrame', radius = 16, align = 'stretch', visible = false},
                    },
                },
            },
            ui.card{align = 'stretch', gap = 12,
                ui.row{gap = 16, ui.icon{id = 'microphoneIcon', image = 'plugins/microphone.svg', size = 48, color = 'textMuted'}, ui.label{text = 'Microphone', font = 'heading', grow = 1}, ui.badge{id = 'microphoneState', text = 'Off', tone = 'neutral'}},
                ui.progress{id = 'level', value = 0, tone = 'success', text = 'Level 0.00'},
            },
        },
    }
end

function Camera:exit()
    self.left = true
    self:stopCamera()
    self:stopMicrophone()
    if self.photo then
        ui.removeImage(Camera.snapshot)
    end
    Camera.super.exit(self)
end

-- The front camera, or the default camera of the system without a facing, checks in a row of its own, where a device without a front camera shows the reason as a check that does not apply there. The button of the camera that runs stops it, and the other one changes to its camera.
function Camera:toggleCamera(facing)
    local key = facing or 'camera'
    local running = self.cameraFeed and self.cameraKey
    self:stopCamera()
    if running == key or self.cameraStarts then
        return
    end
    local name = facing and Camera.frontName or Camera.cameraName
    self:start(function()
        self.cameraStarts = true
        self.results:set(key, 'waiting', name, 'The camera starts.')
        local started, _, failure = demo.startCamera(facing)
        self.cameraStarts = false
        if self.left then
            if started then
                demo.stopCameraAsync()
            end
            return
        end
        if failure then
            self.results:failure(key, name, failure)
            return
        end
        local camera = started.facing == 'unspecified' and 'camera' or started.facing .. ' camera'
        self.cameraFeed = demo.cameraStream()
        self.cameraKey = key
        self.cameraFrames = 0
        self.frames = self.cameraFeed:on('frame', function()
            self.cameraFrames = self.cameraFrames + 1
            local state = self.cameraFrames >= Camera.framesToPass and 'pass' or 'waiting'
            self.results:set(key, state, name, string.format('%d frames of the %s of %d by %d pixels reached the texture through %s.', self.cameraFrames, camera, self.cameraFeed.width, self.cameraFeed.height, started.language))
        end)
        ui.setImage(Camera.viewfinder, self.cameraFeed.texture)
        self:set('cameraFrame', {image = Camera.viewfinder, visible = true})
        self:set('cameraOff', {visible = false})
        self:set(key, {text = 'Stop ' .. Camera.buttons[key]})
        self:set('photo', {enabled = true})
    end)
end

-- Runs `body` in a task that lives past the page, because the person may answer the prompt of the system once they left it, and what starts then stops at once.
function Camera:start(body)
    if self.native then
        haylen.spawn(body)
    end
end

function Camera:stopCamera()
    if not self.cameraFeed then
        return
    end
    self.frames:disconnect()
    self.cameraFeed = nil
    demo.stopCameraAsync()
    self:set('cameraFrame', {visible = false})
    self:set('cameraOff', {visible = true})
    self:set(self.cameraKey, {text = 'Start ' .. Camera.buttons[self.cameraKey]})
    self:set('photo', {enabled = false})
    ui.removeImage(Camera.viewfinder)
end

function Camera:takePhoto()
    self:act(function()
        local photo, _, failure = demo.takePhotoAsync():await()
        if failure and failure.code == 'cameraOff' then
            self.results:set('photo', 'info', Camera.photoName, 'The camera is off. Start it before taking a photo.')
            return
        end
        if failure then
            self.results:failure('photo', Camera.photoName, failure)
            return
        end
        local decoded, texture = pcall(graphics.newTexture, photo.jpeg, {filter = 'linear'})
        if not decoded then
            self.results:set('photo', 'fail', Camera.photoName, 'The JPEG of the photo did not decode: ' .. tostring(texture))
            return
        end
        self.photo = texture
        ui.setImage(Camera.snapshot, texture)
        self:set('photoFrame', {image = Camera.snapshot, visible = true})
        self:set('noPhoto', {visible = false})
        local jpeg = photo.jpeg:sub(1, 2) == '\255\216'
        self.results:set('photo', jpeg and 'pass' or 'fail', Camera.photoName, string.format('%s returned %d bytes of JPEG, which decoded into a texture of %d by %d pixels.', photo.language, #photo.jpeg, texture.width, texture.height))
    end)
end

function Camera:toggleMicrophone()
    if self.microphoneFeed then
        self:stopMicrophone()
        return
    elseif self.microphoneStarts then
        return
    end
    self:start(function()
        self.microphoneStarts = true
        self.results:set('microphone', 'waiting', Camera.microphoneName, 'The microphone starts.')
        local started, _, failure = demo.startMicrophone()
        self.microphoneStarts = false
        if self.left then
            if started then
                demo.stopMicrophoneAsync()
            end
            return
        end
        if failure then
            self.results:failure('microphone', Camera.microphoneName, failure)
            return
        end
        self.microphoneFeed = demo.microphoneStream()
        self.levels = 0
        self.levelConnection = demo.on('microphoneLevel', function(level)
            self.levels = self.levels + 1
            self:set('level', {value = math.min(1, level.level * 4), text = string.format('Level %.2f', level.level)})
            local state = self.levels >= 5 and 'pass' or 'waiting'
            self.results:set('microphone', state, Camera.microphoneName, string.format('%s records %d Hz, the app read %d samples of the stream in the last frame, and %d level reports arrived.', started.language, started.sampleRate, self.count or 0, self.levels))
        end)
        self:set('microphone', {text = 'Stop the microphone'})
        self:set('microphoneState', {text = string.format('Recording %d Hz', started.sampleRate), tone = 'success'})
        self:set('microphoneIcon', {color = 'successText'})
    end)
end

function Camera:stopMicrophone()
    if not self.microphoneFeed then
        return
    end
    self.levelConnection:disconnect()
    self.microphoneFeed = nil
    demo.stopMicrophoneAsync()
    self:set('microphone', {text = 'Start the microphone'})
    self:set('microphoneState', {text = 'Off', tone = 'neutral'})
    self:set('microphoneIcon', {color = 'textMuted'})
    self:set('level', {value = 0, text = 'Level 0.00'})
end

function Camera:update(dt)
    Camera.super.update(self, dt)
    if self.microphoneFeed then
        self.count = self.microphoneFeed:read(self.samples)
    end
end

return Camera
