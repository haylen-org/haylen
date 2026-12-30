-- The way between the screens of the project: the menu of categories, the tests of a category and a test, with the last test opened kept in the preferences and the way back after an error.
local events = require('haylen.events')
local haylen = require('haylen')
local input = require('haylen.input')
local log = require('haylen.log')
local preferences = require('haylen.preferences')
local scene = require('haylen.scene')
local storage = require('haylen.storage')

local catalog = require('harness.catalog')
local categoryContent = require('harness.category-content')

local navigation = {}

navigation.transition = {effect = 'fade', duration = 0.3, color = '#FF101418'}

-- The View button of gamepads and the Play/Pause button of TV remotes, which the remotes report as the pause key, move the focus between a test and its controls, next to Tab on keyboards.
navigation.focusAction = {name = 'uiFocus', type = 'button', bindings = {'button:back', 'key:pause'}}

-- Going back while a scene without a GUI covers a test, such as one that the test pushed to show a transition, since no GUI hears the cancel then.
navigation.leaveAction = {name = 'leaveCovered', type = 'button', bindings = {'key:escape', 'button:east'}}

-- Gives the app the action map of the project: the actions a test loads, or none, plus the action that moves the focus between a test and its controls.
function navigation.useActions(document)
    if document then
        input.loadActions(document)
    else
        input.clearActions()
    end
    input.defineAction(navigation.focusAction)
end

-- The test that the launch arguments "--test <code>" name, such as the one a UI test opens, or nil. A code of no test stops the project with the code.
function navigation.launchedTest()
    local arguments = haylen.launchArguments()
    for index, argument in ipairs(arguments) do
        if argument == '--test' then
            local code = arguments[index + 1]
            local test = catalog.byCode[code or '']
            if not test then
                error(string.format('The launch argument "--test" names "%s", which is the code of no test.', tostring(code)), 0)
            end
            return test
        end
    end
    return nil
end

-- The filter of the menu that the launch arguments "--dimension <filter>" name, "all", "2d" or "3d", such as the address of the web page that opens the menu on the tests of 3D, or nil. A name of no filter stops the project with the name.
function navigation.launchedFilter()
    local arguments = haylen.launchArguments()
    for index, argument in ipairs(arguments) do
        if argument == '--dimension' then
            local filter = arguments[index + 1]
            if not catalog.filterShows[filter or ''] then
                error(string.format('The launch argument "--dimension" names "%s", which is none of "all", "2d" and "3d".', tostring(filter)), 0)
            end
            return filter
        end
    end
    return nil
end

-- The ids of the sections that the launch arguments "--section <id>" name, one pair for each section, such as a machine of the cloud that runs the tests of one graphics API, or nil when they name none. An id of no section stops the project with the id.
function navigation.launchedSections()
    local arguments = haylen.launchArguments()
    local sections = nil
    for index, argument in ipairs(arguments) do
        if argument == '--section' then
            local id = arguments[index + 1]
            if not catalog.sectionById(id) then
                error(string.format('The launch argument "--section" names "%s", which is the id of no section.', tostring(id)), 0)
            end
            sections = sections or {}
            sections[id] = true
        end
    end
    return sections
end

function navigation.hasArgument(name)
    for _, argument in ipairs(haylen.launchArguments()) do
        if argument == name then
            return true
        end
    end
    return false
end

-- Whether the launch argument "--run-all" asks for the automatic run, such as a machine of the cloud that runs every test in a window without a person.
function navigation.launchedRunAll()
    return navigation.hasArgument('--run-all')
end

-- Whether the launch argument "--pictures" asks the automatic run for a picture of each test, which a person looks at afterwards.
function navigation.launchedPictures()
    return navigation.hasArgument('--pictures')
end

-- Whether the launch argument "--controls" asks the automatic run on the headless platform to use every control of each test.
function navigation.launchedControls()
    return navigation.hasArgument('--controls')
end

function navigation.lastTest()
    return catalog.byCode[preferences.get('tests.last', '')]
end

function navigation.openCategory(category)
    scene.push(require('harness.category')(category), navigation.transition)
end

-- Opens a test, or the page that says why it cannot run here, and remembers it for the next launch where the storage keeps it, which a second tab of a browser does not.
function navigation.openTest(test)
    preferences.set('tests.last', test.code)
    if not storage.refusal() then
        preferences.save()
    end
    scene.push(navigation.openingScene(test), navigation.transition)
end

-- Opens the test that the launch arguments name over the test list of its category, at once, the way the UI tests start on it. A person did not pick it, so the menu keeps offering the test opened last.
function navigation.openLaunched(test)
    navigation.reopen(test)
    scene.push(navigation.openingScene(test))
end

-- The scene of a test once the content of its category is on the device, and before that the page that shows the download.
function navigation.openingScene(test)
    if catalog.unsupported(test) or categoryContent.isLocal(test.category) then
        return navigation.testScene(test)
    end
    return require('harness.arrival')(test)
end

-- The scene of a test, or of the page that says why it cannot run here.
function navigation.testScene(test)
    local reason = catalog.unsupported(test)
    if reason then
        log.info(string.format('[%s] Unsupported on "%s": %s', test.code, haylen.platform, reason))
        return require('harness.unsupported')(test, reason)
    end
    log.info(string.format('[%s] Opened "%s".', test.code, test.title))
    return require(test.module)(test)
end

function navigation.back()
    scene.pop(navigation.transition)
end

-- Leaves the scenes that cover the test `test` together with the test once the person goes back, also when they did while a transition played. A scene without a GUI that covers a test calls it from its update, and the test loads `navigation.leaveAction` and keeps the size of the stack as it entered in `depth`.
function navigation.followLeave(test)
    test.leaving = test.leaving or input.pressed('leaveCovered')
    if test.leaving and not scene.transitioning() then
        scene.popTo(test.depth - 1, navigation.transition)
    end
end

-- Opens the menu with the test list of the category of `test` on top, focused on the test, the way the project comes back from the error screen.
function navigation.reopen(test)
    scene.clear()
    navigation.useActions(nil)
    scene.push(require('harness.menu')(test and test.category))
    if test then
        scene.push(require('harness.category')(test.category, test))
    end
end

-- The error screen of the engine offers to go back, which returns to the test list of the test that failed instead of restarting the project.
function navigation.install()
    haylen.setRecoverable(true)
    events.on('appErrorRaised', function(error)
        local test = navigation.current
        log.error(string.format('[%s] Error: %s', test and test.code or 'Menu', error.message))
    end)
    events.on('appRecovered', function()
        local test = navigation.current
        navigation.current = nil
        navigation.reopen(test)
    end)
end

return navigation
