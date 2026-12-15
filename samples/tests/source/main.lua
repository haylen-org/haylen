-- Haylen Tests: every feature test of the engine, in a menu of categories, with a code per test. The Native Demo plugin, which starts the app without a window for the UI tests, adds the autoload of `harness.windowless` next to the menu. The headless platform and the launch argument "--run-all" run every test by itself and quit, the launch arguments "--test <code>" open one test, the way the UI tests do, or make the headless run that test alone, and the launch arguments "--dimension <filter>" open the menu on the tests of one dimension, or make the automatic run take only those.
local haylen = require('haylen')
local scene = require('haylen.scene')

local catalog = require('harness.catalog')
local navigation = require('harness.navigation')

catalog.load()
navigation.install()
navigation.useActions(nil)

catalog.setFilter(navigation.launchedFilter() or 'all')
local launched = navigation.launchedTest()
if launched and not catalog.shows(launched) then
    error(string.format('The launch argument "--test" names "%s", which the launch argument "--dimension %s" hides.', launched.code, catalog.filter), 0)
end
if haylen.platform == 'headless' or navigation.launchedRunAll() then
    require('harness.runner').start({quit = true, test = launched})
    return
end

if haylen.launchReason() ~= 'window' then
    haylen.autoload('harness.windowless')
end

if launched then
    navigation.openLaunched(launched)
else
    scene.push(require('harness.menu')())
end
