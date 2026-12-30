-- The pictures, sounds, models and other files that the tests of a category read, which `haylen.json` delivers on demand, so a page shows the menu without downloading them. A category reads the folder of its name and what the `content` of its manifest names, files or folders that end with a slash, while its tests bring by themselves what the `leaves` of the manifest names. In development the same rules hold, so a test that reads a file that its manifest leaves out fails on every platform.
local assets = require('haylen.assets')
local content = require('haylen.content')

local categoryContent = {}

-- The files of the category that are not on the device yet.
function categoryContent.missing(category)
    local missing, seen = {}, {}
    if category.arrived then
        return missing
    end
    local entries = {category.folder .. '/', table.unpack(category.content or {})}
    for _, entry in ipairs(entries) do
        local paths = entry:sub(-1) == '/' and assets.list(entry:sub(1, -2)) or {entry}
        for _, path in ipairs(paths) do
            if not seen[path] and not content.isLocal(path) and not categoryContent.isLeft(category, path) then
                missing[#missing + 1] = path
            end
            seen[path] = true
        end
    end
    category.arrived = #missing == 0
    return missing
end

function categoryContent.isLeft(category, path)
    for _, folder in ipairs(category.leaves or {}) do
        if path:sub(1, #folder) == folder then
            return true
        end
    end
    return false
end

function categoryContent.isLocal(category)
    return #categoryContent.missing(category) == 0
end

-- Downloads what the category lacks while another one plays, so it opens without a wait later.
function categoryContent.prefetch(category)
    content.prefetchAsync(categoryContent.missing(category))
end

-- Brings what the category lacks from a coroutine and returns whether everything can load at once, or else false and the reason. The function `onProgress` hears the bytes that download, and a page then reads in what its browser keeps from an earlier visit, which downloads nothing.
function categoryContent.bring(category, onProgress)
    local missing = categoryContent.missing(category)
    local arrived, reason = content.prefetchAsync(missing, {onProgress = onProgress}):await()
    if arrived then
        arrived, reason = assets.acquireAsync(missing):await()
    end
    return arrived == true, reason
end

return categoryContent
