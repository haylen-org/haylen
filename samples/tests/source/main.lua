-- Haylen Tests: every feature test of the engine, in a menu of categories, with a code per test. The Native Demo plugin, which starts the app without a window for the UI tests, adds the autoload of `harness.windowless` next to the menu, and the autoload of `harness.background-task` shows how its background task ran, which `source/background.lua` finishes in an engine without a window. The headless platform and the launch argument "--run-all" run every test by itself and quit, the launch arguments "--test <code>" open one test, the way the UI tests do, or make the headless run that test alone, and the launch arguments "--dimension <filter>" open the menu on the tests of one dimension, or make the automatic run take only those, and the launch arguments "--section <id>" make the automatic run take only the tests of the sections they name.
local haylen = require('haylen')
local scene = require('haylen.scene')

local catalog = require('harness.catalog')
local navigation = require('harness.navigation')

catalog.load()

catalog.setFilter(navigation.launchedFilter() or 'all')
local launched = navigation.launchedTest()
if launched and not catalog.shows(launched) then
    error(string.format('The launch argument "--test" names "%s", which the launch argument "--dimension %s" hides.', launched.code, catalog.filter), 0)
end
local sections = navigation.launchedSections()
if launched and sections and not sections[launched.category.section.id] then
    error(string.format('The launch argument "--test" names "%s", which lies outside the sections of the launch arguments "--section".', launched.code), 0)
end

-- An error of the launch arguments above stops the project, and from here on every error goes back to the tests.
navigation.install()
navigation.useActions(nil)
if haylen.platform == 'headless' or navigation.launchedRunAll() then
    require('harness.runner').start({quit = true, test = launched})
    return
end

haylen.autoload('harness.opened-links')

if haylen.launchReason() ~= 'window' then
    haylen.autoload('harness.windowless')
end

if require('native-demo').supported() then
    haylen.autoload('harness.background-task')
end

if launched then
    navigation.openLaunched(launched)
else
    scene.push(require('harness.menu')())
end
