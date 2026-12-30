-- Every category of the project in menu order, grouped by section, with the tests that the manifest of each category folder lists. A manifest returns its `prefix`, `title`, `description` and `tests`, with the `content` that its tests read outside the folder of the category and the `leaves` that they bring by themselves, as `harness/category-content.lua` describes, and each test has a `code`, its `dimension`, a `title`, a `description`, the `module` of its file in the folder, optionally the `platforms` it runs on with the `unsupported` reason of every other platform, and `world = true` for a test of 3D whose subject is the world itself, which builds its own world instead of the shared stage of `harness/stage3d.lua`, and `passes = {most = 20, reason = '...'}` for a test whose frames need more passes than `harness/pass-count.lua` gives its dimension. The dimension of a test is `2d` for a test that uses no module of 3D, `3d` for a test of 3D and `both` for a test that mixes the 2D and the 3D renderers, and the filter of the menu shows the tests of one dimension.
local haylen = require('haylen')

local catalog = {}

catalog.platforms = {'macos', 'windows', 'linux', 'ios', 'tvos', 'android', 'web', 'headless'}

-- Each section has the `id` that the launch arguments "--section <id>" name to make the automatic run take only its tests.
catalog.sections = {
    {id = 'graphics-2d', title = 'Graphics 2D', folders = {'sprites', 'animation-2d', 'nodes-2d', 'camera-2d', 'text', 'lighting-2d', 'nine-slice', 'particles-2d', 'effects', 'scenes', 'shaders', 'video'}},
    {id = 'graphics-3d', title = 'Graphics 3D', folders = {'graphics-3d', 'materials-3d', 'lighting-3d', 'effects-3d', 'animation-3d', 'nodes-3d', 'models-3d', 'terrain-3d'}},
    {id = 'gameplay-2d', title = 'Gameplay 2D', folders = {'algorithms', 'audio', 'events', 'input', 'physics-2d', 'procedural-2d', 'tiled', 'tween'}},
    {id = 'gameplay-3d', title = 'Gameplay 3D', folders = {'audio-3d', 'navigation', 'physics-3d', 'procedural-3d'}},
    {id = '2d-and-3d', title = '2D and 3D', folders = {'hybrid', 'snapshots'}},
    {id = 'interface', title = 'Interface', folders = {'interface', 'accessibility', 'orientation', 'safe-area'}},
    {id = 'system', title = 'System', folders = {'delivery', 'development', 'files', 'localization', 'native', 'network', 'platform', 'plugins', 'preferences', 'standard-modules', 'xr'}},
    {id = 'stress', title = 'Stress', folders = {'stress'}},
}

catalog.dimensions = {['2d'] = true, ['3d'] = true, both = true}

-- The filters of the menu by the dimension of the tests. A test of both dimensions shows under each of them.
catalog.filters = {{id = 'all', text = 'All'}, {id = '2d', text = '2D'}, {id = '3d', text = '3D'}}
catalog.filterShows = {all = catalog.dimensions, ['2d'] = {['2d'] = true, both = true}, ['3d'] = {['3d'] = true, both = true}}

-- The mark of a test in its list row and its header. A test of 2D carries its mark only next to tests of another dimension, so no list leaves a dimension to be guessed from a missing mark.
catalog.dimensionBadges = {['2d'] = '2D', ['3d'] = '3D', both = '2D and 3D'}

-- The filter that the menu shows, which lasts while the project runs.
catalog.filter = 'all'

catalog.categories = {}
catalog.tests = {}
catalog.byCode = {}

-- The titles of tests name the functions and modules they show, such as "ffi", so the header and the lists draw them without ligatures.
catalog.titleStyle = {fonts = {heading = {ligatures = false}, button = {ligatures = false}}}

-- Checks a test of a manifest, so a mistake in a manifest stops the project at start with the code and the field that is wrong.
function catalog.check(category, test)
    local code = test.code
    if type(code) ~= 'string' or not code:match('^' .. category.prefix .. '%-%d%d%d$') then
        error(string.format('The test "%s" of the category "%s" needs a code like "%s-001".', tostring(code), category.folder, category.prefix), 0)
    end
    if catalog.byCode[code] then
        error(string.format('The code "%s" is used by more than one test.', code), 0)
    end
    if not catalog.dimensions[test.dimension] then
        error(string.format('The test "%s" needs a "dimension" of "2d", "3d" or "both".', code), 0)
    end
    if test.world ~= nil and (test.world ~= true or test.dimension == '2d') then
        error(string.format('The test "%s" takes "world = true" only as a test of 3D whose subject is the world itself.', code), 0)
    end
    if test.passes and not (math.type(test.passes.most) == 'integer' and type(test.passes.reason) == 'string') then
        error(string.format('The "passes" of the test "%s" need a whole number "most" and a "reason".', code), 0)
    end
    for _, field in ipairs({'title', 'description', 'module'}) do
        if type(test[field]) ~= 'string' or test[field] == '' then
            error(string.format('The test "%s" needs a "%s".', code, field), 0)
        end
    end

    local runs = {}
    for _, platform in ipairs(test.platforms or catalog.platforms) do
        runs[platform] = true
    end
    for _, platform in ipairs(catalog.platforms) do
        if not runs[platform] and not (test.unsupported and test.unsupported[platform]) then
            error(string.format('The test "%s" does not run on "%s" and needs the reason in "unsupported".', code, platform), 0)
        end
    end
end

function catalog.load()
    for _, section in ipairs(catalog.sections) do
        section.categories = {}
        for _, folder in ipairs(section.folders) do
            local category = require('categories.' .. folder .. '.manifest')
            category.folder = folder
            category.section = section
            for _, test in ipairs(category.tests) do
                catalog.check(category, test)
                test.category = category
                test.module = 'categories.' .. folder .. '.' .. test.module
                catalog.byCode[test.code] = test
                catalog.tests[#catalog.tests + 1] = test
            end
            category.mixed = catalog.mixes(category.tests)
            section.categories[#section.categories + 1] = category
            catalog.categories[#catalog.categories + 1] = category
        end
    end
end

-- The section with the id, or nil.
function catalog.sectionById(id)
    for _, section in ipairs(catalog.sections) do
        if section.id == id then
            return section
        end
    end
    return nil
end

-- Picks the filter of the menu by its id, which is "all", "2d" or "3d".
function catalog.setFilter(filter)
    if not catalog.filterShows[filter] then
        error(string.format('The filter "%s" is none of "all", "2d" and "3d".', tostring(filter)), 0)
    end
    catalog.filter = filter
end

-- Whether the filter of the menu shows the test.
function catalog.shows(test)
    return catalog.filterShows[catalog.filter][test.dimension] == true
end

-- The tests of the category that the filter of the menu shows, in menu order.
function catalog.shownTests(category)
    local tests = {}
    for _, test in ipairs(category.tests) do
        if catalog.shows(test) then
            tests[#tests + 1] = test
        end
    end
    return tests
end

-- Whether the tests are of more than one dimension.
function catalog.mixes(tests)
    for _, test in ipairs(tests) do
        if test.dimension ~= tests[1].dimension then
            return true
        end
    end
    return false
end

-- The mark of the dimension of a test, or nil for a test of 2D among tests of 2D alone. The flag `mixed` tells that the test is shown among tests of another dimension.
function catalog.badge(test, mixed)
    if test.dimension == '2d' and not mixed then
        return nil
    end
    return catalog.dimensionBadges[test.dimension]
end

-- Returns the reason the test cannot run on this platform, or nothing when it runs here.
function catalog.unsupported(test)
    if not test.platforms then
        return nil
    end
    for _, platform in ipairs(test.platforms) do
        if platform == haylen.platform then
            return nil
        end
    end
    return test.unsupported[haylen.platform]
end

-- Returns the tests that the filter of the menu shows and whose code or title contains every word of the query, ignoring case.
function catalog.search(query)
    local words = {}
    for word in query:lower():gmatch('%S+') do
        words[#words + 1] = word
    end
    local found = {}
    for _, test in ipairs(catalog.tests) do
        local text = (test.code .. ' ' .. test.title):lower()
        local matches = catalog.shows(test)
        for _, word in ipairs(words) do
            if not text:find(word, 1, true) then
                matches = false
                break
            end
        end
        if matches then
            found[#found + 1] = test
        end
    end
    return found
end

return catalog
