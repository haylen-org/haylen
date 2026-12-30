-- Runs every test that this platform supports and that the filter of the menu shows, one after the other for a few seconds each, and lists the tests that raised an error, failed a check, did not do what they expect of themselves or whose scene failed to load with their codes, and the tests that did not run with the reason. The menu starts it with "Run all", and the headless platform and the launch argument "--run-all" start it by themselves and quit once every test ran. The launch argument "--controls" makes the headless run use every control of a test once its time passed. The run takes no input, so it keeps the screen on until it ends.
local events = require('haylen.events')
local graphics = require('haylen.graphics')
local haylen = require('haylen')
local log = require('haylen.log')
local scene = require('haylen.scene')
local storage = require('haylen.storage')
local timer = require('haylen.timer')
local ui = require('haylen.ui')
local viewport = require('haylen.viewport')
local window = require('haylen.window')

local catalog = require('harness.catalog')
local categoryContent = require('harness.category-content')
local Controls = require('harness.controls')
local navigation = require('harness.navigation')
local PassCount = require('harness.pass-count')
local shard = require('harness.shard')
local Unsupported = require('harness.unsupported')
local Verdict = require('harness.verdict')
local Walk = require('harness.walk')

local runner = {}

runner.seconds = 2

-- The longest a test runs while the automatic run still takes it through its steps, a check still waits or its view of 3D is still empty, and how often the run asks once its seconds passed.
runner.longestSeconds = 20
runner.settleSeconds = 0.25

-- How long a test that the run opened again, after a control left it or raised an error, runs before the run uses the rest of its controls.
runner.reopenSeconds = 0.5

-- The words of the caption of the run that name the tests of the filter of the menu.
runner.dimensionWords = {all = '', ['2d'] = '2D ', ['3d'] = '3D '}

-- The screen under the tests while they run, with the progress, and the failures once every test ran.
local Progress = haylen.class('Progress')

function Progress:enter()
    window.setBackLeavesApp(false)
    self.gui = ui.mount(ui.column{
        padding = {32, 48},
        gap = 24,
        onCancel = function() runner.stop() end,
        ui.row{gap = 24, align = 'start',
            ui.button{id = 'back', text = 'Back', onClick = function() runner.stop() end},
            ui.pageHeader{title = 'Run all', caption = string.format('Every %stest that runs on "%s", for %d seconds each.', runner.dimensionWords[catalog.filter], haylen.platform, runner.seconds), grow = 1},
        },
        ui.label{id = 'progress', text = '', font = 'heading'},
        ui.scroll{grow = 1, ui.column{id = 'failures', gap = 8, padding = {0, 24, 0, 0}}},
    }, {owner = self})
    self.gui:command('back', 'focus')
    runner.show()
end

-- Shows how far the run is, and the failures so far.
function runner.show()
    local gui = runner.screen and runner.screen.gui
    if not gui then
        return
    end
    local total = #runner.queue
    local text = runner.index > total and runner.summary() or string.format('Running %d of %d, %d failed so far.', runner.index, total, #runner.failedCodes())
    gui:set('progress', {text = text})
    local rows = {}
    for index, failure in ipairs(runner.failures) do
        rows[index] = ui.label{text = string.format('%s  %s: %s', failure.test.code, failure.test.title, failure.message), color = 'dangerText'}
    end
    for _, idle in ipairs(runner.idle) do
        rows[#rows + 1] = ui.label{text = string.format('%s  %s did not run: %s', idle.test.code, idle.test.title, idle.reason), color = 'textMuted'}
    end
    gui:replaceChildren('failures', rows)
end

-- The codes of the tests that failed, each once, in the order they failed in.
function runner.failedCodes()
    local codes, listed = {}, {}
    for _, failure in ipairs(runner.failures) do
        local code = failure.test.code
        if not listed[code] then
            listed[code] = true
            codes[#codes + 1] = code
        end
    end
    return codes
end

-- How many tests passed, failed and did not run, in a sentence.
function runner.summary()
    local failed = #runner.failedCodes()
    return string.format('Of %d tests, %d passed, %d failed and %d did not run.', #runner.queue, #runner.queue - failed - #runner.idle, failed, #runner.idle)
end

-- Puts the progress screen alone on the stack, dropping whatever the last test left there.
function runner.reset()
    scene.clear()
    navigation.useActions(nil)
    runner.screen = Progress()
    scene.push(runner.screen)
end

-- The launch argument "--pictures" saves a picture of each test as its time ends. The option "quit" ends the app once every test ran, with the status 1 when any test failed, and the option "test" runs that test of the catalog alone.
function runner.start(options)
    runner.quits = options ~= nil and options.quit == true
    runner.takesPictures = navigation.launchedPictures()
    runner.usesControls = haylen.platform == 'headless' and navigation.launchedControls()
    runner.controls = nil
    local only = options and options.test
    local sections = navigation.launchedSections()
    runner.queue = {}
    for _, test in ipairs(catalog.tests) do
        local inSections = sections == nil or sections[test.category.section.id] == true
        if not catalog.unsupported(test) and catalog.shows(test) and inSections and (only == nil or test == only) then
            runner.queue[#runner.queue + 1] = test
        end
    end

    -- The headless player runs only the categories of its shard when several machines share the run.
    local shardIndex, shardCount = nil, nil
    if haylen.platform == 'headless' and only == nil then
        shardIndex, shardCount = shard.read()
    end
    if shardIndex then
        runner.queue = shard.select(runner.queue, shardIndex, shardCount)
    end
    runner.index = 0
    runner.failures = {}
    runner.idle = {}

    -- A test that some platform cannot run shows its code on the page that says why, which reads it from the class of the test.
    for _, test in ipairs(catalog.tests) do
        if test.platforms and not Unsupported.codeOf(require(test.module)) then
            runner.failures[#runner.failures + 1] = {test = test, message = 'The test keeps no code on its class, so the page that says why it cannot run here shows none.'}
            log.error(string.format('[%s] Failed: %s', test.code, runner.failures[#runner.failures].message))
        end
    end

    -- A warning or an error that the log shows after the run used a control fails the test like an error of its code. The lines of the harness hold the code of a test, and the error screen writes the error that the run already heard.
    if runner.usesControls then
        runner.sink = log.addSink(function(lines) runner.hearLog(lines) end, {level = 'warning'})
    end

    runner.screenKeptOn = window.keepScreenOn()
    window.setKeepScreenOnAsync(true)

    -- An error of a test is written down with its code, and the run goes on from the progress screen with the next test.
    runner.connections = {}
    runner.connections[1] = events.on('appErrorRaised', function(error)
        local test = runner.queue[runner.index]
        local message = error.message
        if runner.controls then
            runner.controls:stop()
            message = string.format('%s\nThe run had just used %s.\n%s', message, runner.controls.current, error.traceback or '')
        end
        runner.failures[#runner.failures + 1] = {test = test, message = message}
        log.error(string.format('[%s] Failed: %s', test.code, message))
        haylen.recover()
        return true
    end, {priority = 10})
    runner.connections[2] = events.on('appRecovered', function()
        runner.reset()
        if runner.walking then
            runner.walking = false
            runner.controls:finish()
            runner.controls = nil
            runner.next()
        elseif runner.controls then
            runner.reopen(runner.queue[runner.index])
        else
            runner.next()
        end
        return true
    end, {priority = 10})
    -- A check of a test that fails fails the test once, while the test goes on until its time ends.
    runner.connections[4] = events.on('testCheckFailed', function(check)
        local test = runner.queue[runner.index]
        local failure = runner.failures[#runner.failures]
        if test == nil or check.code ~= test.code or (failure and failure.test == test) then
            return
        end
        local message = check.message
        if runner.controls then
            message = string.format('%s The run had just used %s.', message, runner.controls.current)
        end
        runner.failures[#runner.failures + 1] = {test = test, message = message}
        log.error(string.format('[%s] Failed: %s', test.code, message))
    end)
    -- A test whose scene fails to load fails, no view of it ever shows, and the progress screen stays until the test's time ends.
    runner.connections[3] = events.on('sceneLoadFailed', function(event)
        if event.scene ~= runner.current then
            return
        end
        local test = runner.queue[runner.index]
        runner.failures[#runner.failures + 1] = {test = test, message = event.error}
        log.error(string.format('[%s] Failed to load: %s', test.code, event.error))
        runner.view.waits = false
        runner.show()
    end, {priority = 10})

    if shardIndex then
        log.info(string.format('Running %d tests on "%s", the shard %d of %d.', #runner.queue, haylen.platform, shardIndex, shardCount))
    else
        log.info(string.format('Running %d tests on "%s".', #runner.queue, haylen.platform))
    end
    runner.reset()
    runner.next()
end

function runner.next()
    if runner.timer then
        runner.timer:cancel()
    end
    runner.stopWatching()
    runner.index = runner.index + 1
    runner.show()
    local test = runner.queue[runner.index]
    if not test then
        runner.finish()
        return
    end

    if categoryContent.isLocal(test.category) then
        runner.open(test)
    else
        runner.bring(test)
    end
    runner.bringNext(test)
end

-- Opens the test once the content of its category arrived. A category whose content does not come fails each of its tests with the reason.
function runner.bring(test)
    haylen.spawn(function()
        local arrived, reason = categoryContent.bring(test.category)
        if arrived then
            runner.open(test)
            return
        end
        runner.failures[#runner.failures + 1] = {test = test, message = reason}
        log.error(string.format('[%s] Failed: %s', test.code, reason))
        runner.next()
    end, {owner = runner.screen})
end

-- Brings the content of the next category of the run while the tests of this one play, so the run seldom waits.
function runner.bringNext(test)
    for index = runner.index + 1, #runner.queue do
        local category = runner.queue[index].category
        if category ~= test.category then
            if not category.asked and not categoryContent.isLocal(category) then
                category.asked = true
                categoryContent.prefetch(category)
            end
            return
        end
    end
end

function runner.open(test)
    log.info(string.format('[%s] Running "%s".', test.code, test.title))
    runner.current = require(test.module)(test)
    scene.push(runner.current)
    runner.watched = nil
    runner.view = {waits = test.dimension == '3d', drawn = false, empty = 0}
    runner.passCount = PassCount(test)
    runner.verdict = Verdict(runner.current, runner.screen)
    runner.watch = timer.every(0, function()
        runner.watchStage(test)
        runner.watchView(test)
        runner.passCount:addFrame()
        runner.verdict:update(haylen.unscaledDelta())
    end, {processMode = 'always', unscaled = true})
    -- The run counts real frames whatever a test does to the time scale or the game pause.
    runner.timer = timer.after(runner.seconds, function() runner.settle(test, runner.seconds) end, {processMode = 'always', unscaled = true})
end

-- Ends the test once the automatic run took it through its steps, what it expects of itself settled and its view of 3D showed its scene for the seconds of a test, or fails it once it ran for the longest time that the run gives it.
function runner.settle(test, elapsed)
    runner.timer = nil
    local touring = runner.current and runner.current:isTouring()
    local view = runner.view
    local verdict = runner.verdict
    local open = verdict:isOpen() and not runner.hasFailed(test)
    local rest = (touring or view.waits or open) and runner.settleSeconds or runner.seconds + view.empty - elapsed
    if rest > 0 and (elapsed < runner.longestSeconds or (open and verdict:isExpecting())) then
        runner.timer = timer.after(rest, function() runner.settle(test, elapsed + rest) end, {processMode = 'always', unscaled = true})
        return
    end
    if touring then
        local message = string.format('The automatic run did not take the test through its steps within %d seconds.', runner.longestSeconds)
        runner.failures[#runner.failures + 1] = {test = test, message = message}
        log.error(string.format('[%s] Failed: %s', test.code, message))
    end
    if view.waits then
        local message = string.format('The view of 3D stayed empty for %.1f seconds, since a part of what it shows never got ready.', view.empty)
        runner.failures[#runner.failures + 1] = {test = test, message = message}
        log.error(string.format('[%s] Failed: %s', test.code, message))
    end
    verdict:conclude()
    if verdict.problem and not runner.hasFailed(test) then
        runner.failures[#runner.failures + 1] = {test = test, message = verdict.problem}
        log.error(string.format('[%s] Failed: %s', test.code, verdict.problem))
    end
    if runner.takesPictures then
        runner.takePicture(test)
    elseif runner.usesControls then
        runner.controls = Controls(test)
        runner.useControls(test)
    else
        runner.complete(test)
    end
end

function runner.hearLog(lines)
    local controls = runner.controls
    for _, line in ipairs(lines) do
        if controls and not controls.writesLog and not line.message:find('%[%u%w*%-%d+%]') and not line.message:find('The app stopped with an error', 1, true) then
            local test = runner.queue[runner.index]
            local message = string.format('The log shows "%s" after the run used %s.', line.message, controls.current)
            runner.failures[#runner.failures + 1] = {test = test, message = message}
            log.error(string.format('[%s] Failed: %s', test.code, message))
        end
    end
end

-- Uses the controls of the test that the run did not use yet, and opens the test again as often as one of them leaves it.
function runner.useControls(test)
    runner.stopWatching()
    runner.controls:start(runner.current, function(finished)
        if finished then
            runner.walk(test)
        else
            log.info(string.format('[%s] The test ended after the run used %s.', test.code, runner.controls.current))
            runner.reset()
            runner.reopen(test)
        end
    end)
end

-- Takes the way of a person to a test whose controls the run used, through the search of the menu and back, and fails the test when the way ends somewhere.
function runner.walk(test)
    runner.flush(test)
    runner.controls:finish()
    scene.clear()
    navigation.useActions(nil)
    local menu = require('harness.menu')(test.category)
    scene.push(menu)
    runner.walking = true
    runner.controls = Walk(test, menu)
    runner.controls:start(menu, function(problem)
        runner.controls:finish()
        runner.controls = nil
        runner.walking = false
        if problem then
            runner.failures[#runner.failures + 1] = {test = test, message = problem}
            log.error(string.format('[%s] Failed: %s', test.code, problem))
        end
        runner.reset()
        runner.close(test)
    end)
end

-- Opens the test again for the controls that are left, and fails it once it ended too often to ever get through them.
function runner.reopen(test)
    local controls = runner.controls
    controls.opens = controls.opens + 1
    if controls.opens > Controls.mostOpens then
        local message = string.format('The test ended %d times before the run used all of its controls, the last time after %s.', Controls.mostOpens, controls.current)
        runner.failures[#runner.failures + 1] = {test = test, message = message}
        log.error(string.format('[%s] Failed: %s', test.code, message))
        controls:finish()
        runner.controls = nil
        runner.next()
        return
    end

    runner.current = require(test.module)(test)
    scene.push(runner.current)
    runner.timer = timer.after(runner.reopenSeconds, function() runner.useControls(test) end, {processMode = 'always', unscaled = true})
end

-- Saves what the window shows as the time of the test ends in the storage of the app, and goes on once the file is written. A test that fails meanwhile takes the run on by itself, which ends the task with the progress screen of that test.
function runner.takePicture(test)
    haylen.spawn(function()
        local shot = graphics.captureScreenAsync():await()
        local png = shot:encodePngAsync():await()
        storage.writeTextAsync(string.format('pictures/%s.png', test.code), png):await()
        runner.complete(test)
    end, {owner = runner.screen})
end

-- Writes down how the test ended and starts the next one.
function runner.complete(test)
    runner.flush(test)
    runner.close(test)
end

function runner.close(test)
    if not runner.hasFailed(test) then
        local problem = runner.passCount:problem()
        local reason = runner.verdict.reason
        if problem then
            runner.failures[#runner.failures + 1] = {test = test, message = problem}
            log.error(string.format('[%s] Failed: %s', test.code, problem))
        elseif reason then
            runner.idle[#runner.idle + 1] = {test = test, reason = reason}
            log.info(string.format('[%s] Not run: %s', test.code, reason))
        else
            log.info(string.format('[%s] Passed%s.', test.code, runner.verdict.rest))
        end
    end
    scene.popTo(1)
    runner.next()
end

function runner.hasFailed(test)
    local failure = runner.failures[#runner.failures]
    return failure ~= nil and failure.test == test
end

-- The play area of a test keeps its size from the first frame that lays it out while the window and its safe area keep theirs, so nothing that the test shows moves under the person, and a test whose play area changes alone fails once.
function runner.watchStage(test)
    local visible, safe = viewport.visibleRect(), viewport.safeRect()
    local screen = string.format('%g %g %g %g %g %g', visible.width, visible.height, safe.x, safe.y, safe.width, safe.height)
    local gui = runner.current and runner.current.gui
    local stage = gui and gui:bounds('stage')
    if not stage then
        return
    end
    local watched = runner.watched
    if not watched or watched.screen ~= screen then
        runner.watched = {width = stage.width, height = stage.height, screen = screen}
        return
    end
    if watched.width == stage.width and watched.height == stage.height then
        return
    end
    local message = string.format('The play area changed from %.1f by %.1f to %.1f by %.1f units while the window and its safe area kept their size.', watched.width, watched.height, stage.width, stage.height)
    runner.watched = {width = stage.width, height = stage.height, screen = screen}
    local failure = runner.failures[#runner.failures]
    if failure and failure.test == test then
        return
    end
    runner.failures[#runner.failures + 1] = {test = test, message = message}
    log.error(string.format('[%s] Failed: %s', test.code, message))
end

-- A view of 3D stays empty while its scene loads and while the programs of its first opening compile, so a test of 3D shows its scene from the first complete frame that drew it, which the engine tells of the frame before this one. The log says how long the view stayed empty.
function runner.watchView(test)
    local view = runner.view
    if not view.waits then
        return
    end
    if view.drawn and haylen.frameComplete() then
        view.waits = false
        log.info(string.format('[%s] The view of 3D showed its scene after %.2f seconds.', test.code, view.empty))
        return
    end
    view.empty = view.empty + haylen.unscaledDelta()
    view.drawn = scene.state(runner.current) == 'active'
end

function runner.stopWatching()
    if runner.watch then
        runner.watch:cancel()
        runner.watch = nil
    end
end

-- Writes the last lines of the checks of the test that ends, and fails it when the log still lags behind its cards, so the log of a run ends with the numbers that the screen shows.
function runner.flush(test)
    local results = runner.current and runner.current.results
    if not results then
        return
    end
    results:flush()
    if results:isLogged() then
        return
    end
    local message = 'The log does not show the last lines of the checks.'
    runner.failures[#runner.failures + 1] = {test = test, message = message}
    log.error(string.format('[%s] Failed: %s', test.code, message))
end

-- A run that quits ends the app once every test ran, with the status 1 when any test failed, which the headless player and the desktop player exit with.
function runner.finish()
    local codes, idle = runner.failedCodes(), {}
    for index, entry in ipairs(runner.idle) do
        idle[index] = entry.test.code
    end
    runner.disconnect()
    window.setKeepScreenOnAsync(runner.screenKeptOn)
    log.info(string.format('The run took %d frames.', haylen.frameIndex()))
    log.info(runner.summary())
    if #idle > 0 then
        log.info(string.format('Did not run: %s.', table.concat(idle, ', ')))
    end
    if #codes > 0 then
        log.error(string.format('Failed: %s.', table.concat(codes, ', ')))
    end
    if runner.quits then
        haylen.quit({status = #codes == 0 and 0 or 1})
    end
end

function runner.disconnect()
    for _, connection in ipairs(runner.connections) do
        connection:disconnect()
    end
    runner.connections = {}
    if runner.sink then
        runner.sink:disconnect()
        runner.sink = nil
    end
end

-- Leaves the run for the menu.
function runner.stop()
    if runner.timer then
        runner.timer:cancel()
        runner.timer = nil
    end
    runner.stopWatching()
    runner.disconnect()
    window.setKeepScreenOnAsync(runner.screenKeptOn)
    navigation.reopen(nil)
end

return runner
