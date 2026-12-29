-- Lua API of the stand-in of the test library of the engine in the browser, which loads no native libraries, so the web part of this plugin answers the functions of the library as its own methods. The tests load it with `require('native-test')`.
local bridge = require('haylen.bridge')

local handle = bridge.plugin('native-test')
local nativeTest = {}

-- Calls the function `name` of the library in the browser, such as `add`, `pointAdd` or `reportLater`, which the page answers with its result.
function nativeTest.callAsync(name, params)
    return handle:callAsync(name, params)
end

return nativeTest
