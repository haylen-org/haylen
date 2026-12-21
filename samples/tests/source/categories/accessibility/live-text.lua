-- A field hands screen readers the characters, words and lines of its text with its selection, and a reader selects in it and replaces parts of it. A status label is a polite live element, which tells each change after what the reader says now, and an alert is assertive and tells its changes at once. The buttons of the panel act on the field the way a screen reader does, through `accessibility.perform`.
local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')

local LiveText = haylen.class('LiveText', Test)

LiveText.code = [[
ui.textField{id = 'note', value = 'Meet at the old pier'}
ui.label{id = 'status', text = 'Saved', accessibilityLive = 'polite'}
ui.alert{id = 'warning', title = 'Low battery'}  -- Alerts are assertive.
accessibility.perform(field.id, 'setSelection', {selectionStart = 8, selectionEnd = 11})
accessibility.perform(field.id, 'replaceText', {selectionStart = 8, selectionEnd = 11, text = 'a'})]]

LiveText.text = 'Meet at the old pier'

-- The element of the field, found by the label its placeholder gives it.
function LiveText.findField()
    for _, element in ipairs(accessibility.elements()) do
        if element.label == 'Note' then
            return element
        end
    end
    return nil
end

function LiveText:enter()
    self.enabled = accessibility.treeEnabled()
    accessibility.setTreeEnabled(true)
    self.saves = 0
    self.warnings = 0
    self.shown = ''
    self:frame{
        stage = false,
        hint = 'With VoiceOver, TalkBack or a screen reader of the browser, move through the note by character, word and line, and hear the status and the alert as they change.',
        code = LiveText.code,
        content = {
            ui.card{gap = 16,
                ui.pageHeader{title = 'Note', caption = 'Text that a screen reader moves through'},
                ui.textField{id = 'note', value = LiveText.text, placeholder = 'Note'},
                ui.label{id = 'status', text = 'Not saved yet', accessibilityLive = 'polite'},
                ui.alert{id = 'warning', tone = 'warning', title = 'The battery is fine'},
            },
        },
        controls = {
            ui.sectionTitle{text = 'Act like a screen reader'},
            ui.button{text = 'Select "the"', onClick = function() self:act('setSelection', {selectionStart = 8, selectionEnd = 11}) end},
            ui.button{text = 'Replace "the" with "a"', onClick = function() self:act('replaceText', {selectionStart = 8, selectionEnd = 11, text = 'a'}) end},
            ui.button{text = 'Restore the note', onClick = function() self:set('note', {value = LiveText.text}) end},
            ui.sectionTitle{text = 'Live elements'},
            ui.button{text = 'Save, said politely', onClick = function() self:save() end},
            ui.button{text = 'Warn, said at once', onClick = function() self:warn() end},
            ui.sectionTitle{text = 'Text of the field'},
            ui.label{id = 'runs', text = '', color = 'textMuted'},
        },
        panelWidth = 560,
    }
end

function LiveText:act(action, options)
    local field = LiveText.findField()
    if field then
        accessibility.perform(field.id, action, options)
    end
end

function LiveText:save()
    self.saves = self.saves + 1
    self:set('status', {text = string.format('Saved %d %s', self.saves, self.saves == 1 and 'time' or 'times')})
end

function LiveText:warn()
    self.warnings = self.warnings + 1
    self:set('warning', {title = string.format('Low battery, warning %d', self.warnings)})
end

function LiveText:exit()
    accessibility.setTreeEnabled(self.enabled)
    LiveText.super.exit(self)
end

-- The readout of the text of the field builds again only when what the reader sees changes.
function LiveText:update(dt)
    LiveText.super.update(self, dt)
    local field = LiveText.findField()
    if not field or not field.text then
        return
    end
    local text = field.text
    local shown = string.format('Characters %d, words %d, lines %d, selection %d to %d', text.characters, #text.wordStarts, #text.lineStarts, text.selectionStart, text.selectionEnd)
    if shown ~= self.shown then
        self.shown = shown
        self:set('runs', {text = shown})
    end
    self:status(string.format('The note reads "%s", and the status was saved %d %s.', field.value, self.saves, self.saves == 1 and 'time' or 'times'))
end

return LiveText
