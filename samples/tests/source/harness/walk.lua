-- The way of a person to a test and back, which the automatic run with `--controls` takes after it used the controls of the test: with a gamepad it types the code into the search of the menu, opens the test with the return key, goes back, and moves on in the menu, which has to hold the focus again.
local accessibility = require('haylen.accessibility')
local haylen = require('haylen')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local Controls = require('harness.controls')

local Walk = haylen.class('Walk', Controls)

-- The most presses of the button that goes back, since a dialog or a scene over the test takes the first ones, how many frames the last one holds it, for a test that shows every tap of the button and leaves once it is held for a second, and the most frames that a screen of the way may take to come.
Walk.mostBacks = 6
Walk.backFrames = 90
Walk.arrivalFrames = 1200

function Walk:init(test, menu)
    Walk.super.init(self, test)
    self.menu = menu
    self.current = 'the way through the menu'
end

-- Returns what `find` returns once it finds something, or nil when it finds nothing for too long.
function Walk.await(find)
    for _ = 1, Walk.arrivalFrames do
        local found = find()
        if found then
            return found
        end
        coroutine.yield()
    end
    return nil
end

function Walk.findSearch()
    for _, element in ipairs(accessibility.elements()) do
        if element.role == 'textField' then
            return element
        end
    end
    return nil
end

-- Returns the sentence that says where the way ended, or nil once it led back into the menu.
function Walk:run()
    local search = Walk.await(Walk.findSearch)
    if not search or not self:focus(search) then
        return 'The search of the menu does not take the focus of a gamepad.'
    end

    self:press('south')
    accessibility.perform(search.id, 'replaceText', {selectionStart = 0, selectionEnd = search.text and search.text.characters or 0, text = self.test.code})
    Controls.rest()
    self:press('south')
    if not Walk.await(function() return scene.top() ~= self.menu and not scene.transitioning() end) then
        return 'The return key of the search does not open the test.'
    end

    Controls.rest()
    for index = 1, Walk.mostBacks do
        if scene.top() == self.menu then
            break
        end
        self:press('east', index == Walk.mostBacks and Walk.backFrames or nil)
        Controls.rest(Controls.coverFrames)
    end
    if scene.top() ~= self.menu then
        return 'The button that goes back does not lead to the menu.'
    end
    if not ui.focused() then
        return 'The menu has no focus once the test closed, so a gamepad goes nowhere from there.'
    end

    self:press('dpadDown')
    Controls.rest()
    return not ui.focused() and 'The menu loses the focus with the first direction after the test.' or nil
end

return Walk
