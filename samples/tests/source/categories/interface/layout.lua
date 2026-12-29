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

-- Text up to this scale leaves the lists of the pages the room of a few rows.
layout.normalText = 1.25

-- Text of this scale and larger gets fewer columns, each at least `columnWidth` times the scale wide, and `fullWidth` is as wide as one column ever has to be.
layout.largeText = 1.75
layout.columnWidth = 420
layout.fullWidth = 1200

-- A length that holds text, such as the width of a label or the side of a slot, grown with the text up to twice its size.
function layout.grown(length)
    return length * math.max(1, math.min(ui.resolvedTextScale(), 2))
end

-- Whether the text is so large that the columns of the pages move below each other.
function layout.stacks()
    return ui.resolvedTextScale() >= layout.largeText
end

-- Whether the text is so large that the region scrolls instead of the lists of a page filling the room that is left.
function layout.scrolls()
    return ui.resolvedTextScale() > layout.normalText
end

-- The `height` of a list that grows with its column: nothing at the normal text size, so the list fills the room that the column leaves it, and the `height` of a few rows once larger text takes that room, so the region scrolls instead.
function layout.room(height)
    return layout.scrolls() and height or 0
end

-- A row of columns that fills the test, as `layout.sideBySide` places them, whose columns take the height of their content once larger text needs more than the region has, and move below each other once large text leaves them too little width.
function layout.columns(node)
    if layout.stacks() then
        local scale = ui.resolvedTextScale()
        node.wrap = true
        for _, child in ipairs(node) do
            child.minWidth = child.grow and math.min(layout.columnWidth * scale, layout.fullWidth) or child.minWidth
        end
    end
    node.grow = node.grow or (layout.scrolls() and 0 or 1)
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
