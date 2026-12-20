-- The method `platform-sample.echo` of the plugin `platform-sample`, which native code answers on every platform that builds it: the test checks the echo, the count of characters and the language that answered, and that an empty text fails. Where no native code runs, such as the desktop player, the call fails with the code `noHandler`, which the test reports as info.
local haylen = require('haylen')
local json = require('json')
local ui = require('haylen.ui')

local SampleTest = require('categories.platform.sample-test')
local platformSample = require('platform-sample')

local CustomHandler = haylen.class('CustomHandler', SampleTest)

-- The platform, the file, its folder in the plugin and where the file registers the handler.
CustomHandler.sources = {
    {'Android', 'PlatformSamplePlugin.java', 'android/src/main/java/com/haylen/plugins/platformsample', 'registered in "onLoad", which the meta-data of the manifest of the module names.'},
    {'Apple', 'PlatformSamplePlugin.m', 'apple', 'registered in "loadWithContext:", which the runtime calls for the class of "plugin.json".'},
    {'Web', 'platform-sample.js', 'web', 'registered in "load", which the loader calls before the runtime starts.'},
}

function CustomHandler:enter()
    self.text = 'Hello from Lua, olá'
    local sources = {ui.label{text = 'Where each platform answers it', font = 'heading'}}
    for _, source in ipairs(CustomHandler.sources) do
        sources[#sources + 1] = ui.column{gap = 4,
            ui.row{gap = 12, ui.badge{text = source[1], tone = 'accent', width = 130}, ui.label{text = source[2], font = 'monospace', color = 'accentText', grow = 1}},
            ui.label{text = string.format('In the folder "%s", %s', source[3], source[4]), font = 'caption', color = 'textMuted'},
        }
    end
    sources[#sources + 1] = ui.label{text = 'Each of these folders is inside "plugins/platform-sample" of the test project.', font = 'caption', color = 'textMuted'}
    self:frame{
        hint = 'Send any text to "platform-sample.echo" again and see which language answered.',
        focus = 'call',
        checksTitle = 'The answers of the handler',
        controls = {
            ui.formField{label = 'Text to send', ui.textField{id = 'text', value = self.text, maxLength = 60, onChange = function(event) self.text = event.value end}},
            ui.button{id = 'call', text = 'Send the text', variant = 'primary', onClick = function() self:run() end},
            ui.label{text = 'Only native code answers a bridge call, so where no native part of the plugin runs, the call fails with the code "noHandler".', color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.panel{grow = 1, align = 'stretch', gap = 20, children = sources},
        },
        code = "local answer, message = platformSample.echo('Hi'):await()\nprint(answer.echo, answer.characters, answer.language)\nlocal _, _, failure = platformSample.echo(''):await()\nprint(failure.code, failure.message)  -- A text is required.",
    }
    self:run()
end

function CustomHandler:run()
    self.results:clear()
    self:checkNative()
    self:spawn(function()
        if self:checkEcho() then
            self:checkEmpty()
        end
    end)
end

-- Sends the text and checks the answer, and returns whether native code answered.
function CustomHandler:checkEcho()
    local name = 'The method "platform-sample.echo" answers'
    self.results:set('echo', 'waiting', name, 'Waiting for the answer.')
    local result, _, failure = platformSample.echo(self.text):await()
    if failure and failure.code == 'noHandler' then
        self.results:set('echo', 'info', name, 'No native code answers here, so the call failed with the code "noHandler": ' .. failure.message)
        return false
    end
    if failure then
        self.results:set('echo', 'fail', name, string.format('%s (code "%s")', failure.message, tostring(failure.code)))
        return true
    end
    local expected = SampleTest.languages[haylen.platform]
    local same = result.echo == self.text and result.characters == utf8.len(self.text) and result.language == expected
    self.results:set('echo', same and 'pass' or 'fail', name, string.format('%s sent back "%s" and counted %s characters, where %s was expected to answer.', tostring(result.language), tostring(result.echo), tostring(result.characters), tostring(expected)))
    return true
end

function CustomHandler:checkEmpty()
    local name = 'An empty text fails'
    local result, _, failure = platformSample.echo(''):await()
    if not failure then
        self.results:set('empty', 'fail', name, 'The method answered ' .. json.encode(result) .. ' instead of failing.')
        return
    end
    local named = failure.message:find('needs a text', 1, true) ~= nil
    self.results:set('empty', named and 'pass' or 'fail', name, string.format('It failed with the code "%s", saying: %s', tostring(failure.code), failure.message))
end

return CustomHandler
