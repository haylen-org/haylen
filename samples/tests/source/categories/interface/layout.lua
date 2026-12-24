-- The layout the interface tests share: rows of columns that start at the top, and titled cards that group the components of one kind.
local ui = require('haylen.ui')

local layout = {}

-- The item icons that the fantasy theme does not paint, which live in `content/interface/icons`.
layout.ownIcons = {apple = true, fish = true, flag = true, hammer = true, sword = true}

-- Returns the path of the item icon `name`, from the icons of the fantasy theme or from the icons of the category.
function layout.icon(name)
    if layout.ownIcons[name] then
        return 'interface/icons/' .. name .. '.png'
    end
    return 'interface/themes/fantasy/icons/' .. name .. '.png'
end

-- Text of this scale and larger gets fewer columns, each at least `columnWidth` times the scale wide, and `fullWidth` is as wide as one column ever has to be.
layout.largeText = 1.75
layout.columnWidth = 420
layout.fullWidth = 1200

-- A length that holds text, such as the width of a label or the side of a slot, grown with the text up to twice its size.
function layout.grown(length)
    return length * math.max(1, math.min(ui.textScale(), 2))
end

-- Whether the text is so large that the columns of the pages move below each other.
function layout.stacks()
    return ui.textScale() >= layout.largeText
end

-- The `minHeight` of a list that fills the rest of its column, so it keeps room for a few rows once the columns stand below each other in the region that scrolls.
function layout.room(height)
    return layout.stacks() and height or 0
end

-- A row of columns that fills the test, as `layout.sideBySide` places them, whose columns move below each other once large text leaves them too little width.
function layout.columns(node)
    if layout.stacks() then
        local scale = ui.textScale()
        node.wrap = true
        for _, child in ipairs(node) do
            child.minWidth = child.grow and math.min(layout.columnWidth * scale, layout.fullWidth) or child.minWidth
        end
    end
    return layout.sideBySide(node)
end

-- A row of columns that fills the test at every text scale, each starting at the top unless it sets its own `align`, for content that fills the region and scrolls inside itself.
function layout.sideBySide(node)
    for _, child in ipairs(node) do
        child.align = child.align or 'start'
    end
    node.gap = node.gap or 24
    node.grow = node.grow or 1
    return ui.row(node)
end

-- A card with a title over the components in the array part of `node`.
function layout.section(title, node)
    table.insert(node, 1, ui.sectionTitle{text = title})
    node.gap = node.gap or 12
    return ui.card(node)
end

return layout
