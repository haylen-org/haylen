-- The product as data: a made-up lounge chair with its parts, the choices of each part with their prices and the look that the model takes from them, and the choices that the person picked. Every change of a choice tells the app through the event "configurationChanged".
local events = require('haylen.events')

local Product = {}

Product.name = 'Dune lounge chair'
Product.description = 'A deep seat on a low frame, made to order in our workshop in six weeks.'
Product.basePrice = 1290

Product.parts = {
    {id = 'fabric', title = 'Fabric', choices = {
        {id = 'sand', name = 'Sand bouclé', price = 0, color = '#FFD9CBB5', roughness = 0.95},
        {id = 'moss', name = 'Moss velvet', price = 120, color = '#FF5E6B45', roughness = 0.6},
        {id = 'clay', name = 'Clay wool', price = 90, color = '#FFB8664A', roughness = 0.9},
        {id = 'ink', name = 'Ink linen', price = 60, color = '#FF2F3440', roughness = 0.85},
        {id = 'fog', name = 'Fog felt', price = 0, color = '#FFA9ADB0', roughness = 1},
    }},
    {id = 'finish', title = 'Legs', choices = {
        {id = 'oak', name = 'Natural oak', price = 0, color = '#FFC49A6C', roughness = 0.55, metallic = 0},
        {id = 'walnut', name = 'Smoked walnut', price = 80, color = '#FF5A3E2B', roughness = 0.5, metallic = 0},
        {id = 'steel', name = 'Black steel', price = 40, color = '#FF2A2A2C', roughness = 0.35, metallic = 1},
        {id = 'brass', name = 'Brushed brass', price = 150, color = '#FFC9A45C', roughness = 0.3, metallic = 1},
    }},
    {id = 'arms', title = 'Arms', choices = {
        {id = 'upholstered', name = 'Upholstered', price = 0},
        {id = 'matching', name = 'In the finish of the legs', price = 110},
        {id = 'none', name = 'Armless', price = -140},
    }},
}

Product.defaults = {fabric = 'sand', finish = 'oak', arms = 'upholstered'}

Product.selection = {}

function Product.part(id)
    for _, part in ipairs(Product.parts) do
        if part.id == id then
            return part
        end
    end
    error('The chair has no part "' .. id .. '".')
end

function Product.find(part, choiceId)
    for _, choice in ipairs(part.choices) do
        if choice.id == choiceId then
            return choice
        end
    end
    error('The part "' .. part.id .. '" has no choice "' .. choiceId .. '".')
end

-- The choice that the person picked for a part.
function Product.chosen(partId)
    local part = Product.part(partId)
    return Product.find(part, Product.selection[partId])
end

function Product.pick(partId, choiceId)
    local part = Product.part(partId)
    Product.find(part, choiceId)
    if Product.selection[partId] == choiceId then
        return
    end
    Product.selection[partId] = choiceId
    events.emit('configurationChanged')
end

function Product.reset()
    for partId, choiceId in pairs(Product.defaults) do
        Product.selection[partId] = choiceId
    end
    events.emit('configurationChanged')
end

function Product.total()
    local total = Product.basePrice
    for _, part in ipairs(Product.parts) do
        total = total + Product.chosen(part.id).price
    end
    return total
end

-- Writes an amount in dollars with its thousands apart, such as "$1,290".
function Product.money(amount)
    local digits = tostring(math.abs(amount))
    local reversed = digits:reverse()
    local grouped = reversed:gsub('(%d%d%d)', '%1,')
    local text = grouped:reverse():gsub('^,', '')
    local sign = amount < 0 and '-' or ''
    return sign .. '$' .. text
end

-- What a choice adds to the price, as its row shows it.
function Product.priceNote(choice)
    if choice.price == 0 then
        return 'Included'
    end
    if choice.price < 0 then
        return 'Takes ' .. Product.money(-choice.price) .. ' off'
    end
    return 'Adds ' .. Product.money(choice.price)
end

for partId, choiceId in pairs(Product.defaults) do
    Product.selection[partId] = choiceId
end

return Product
