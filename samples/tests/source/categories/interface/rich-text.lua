-- The component `ui.richText` with styles, colors, outlines, shadows and glows, links and hints, inline images and icons, lists and tables, animated effects and a dialogue with a typewriter reveal.
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local RichText = haylen.class('RichText', Test)

RichText.code = [[
graphics2d.addTextIcon('coin', assets.texture('interface/themes/fantasy/icons/coin.png', {filter = 'nearest'}), {owner = self})
ui.richText{text = '[b]Bold[/b], [color=gold]gold[/color], [wave]waves[/wave], the [url=map]map[/url] and [icon=coin] coins.', onLink = function(event) open(event.link) end}
ui.richText{id = 'dialogue', text = '[b]Keeper:[/b] You made it.[pause=0.5] Few do.', revealSpeed = 30}
gui:set('dialogue', {text = line, visibleCharacters = 0})  -- Reveals the next line from its start.
gui:set('dialogue', {visibleCharacters = -1})  -- Shows the rest at once.]]

RichText.styles = [==[
[b]Bold[/b], [i]italic[/i], [u]underline[/u], [s]strike[/s] and [code]code()[/code].
[color=#FF6A6A]Colors[/color], [bgcolor=#604C7DFF] backgrounds [/bgcolor], [size=150%]sizes[/size] and [alpha=0.5]alpha[/alpha].
[outline=3 color=#FF402000][color=gold]Outline[/color][/outline], [shadow=3,3 color=#C0000000 blur=2]shadow[/shadow] and [glow=6 color=#FF8000]glow[/glow].
[font=lilitaOne]A font of the fantasy theme[/font] next to the body font.
Twelve coins [img=interface/themes/fantasy/icons/coin.png height=34] or press [icon=confirm height=34] to open the chest [icon=coin height=34].
Read the [url=manual]manual[/url], the [url=map]map[/url] or the [hint=Frequently asked questions]FAQ[/hint].]==]

RichText.blocks = [==[
[ul]
Collect [color=gold]12 wood[/color]
Keep the [wave amp=6]fire[/wave] burning
[/ul]
[ol type=a]
Light the beacon
Wait for the ship
[/ol]
[hr width=100% height=2 color=#3A4058]
[table=3][cell bg=#33FFFFFF padding=12][b]Item[/b][/cell][cell bg=#33FFFFFF padding=12][b]Count[/b][/cell][cell bg=#33FFFFFF padding=12][b]Found at[/b][/cell][cell padding=12]Wood[/cell][cell padding=12]12[/cell][cell padding=12]The palm grove[/cell][cell bg=#14FFFFFF padding=12]Stone[/cell][cell bg=#14FFFFFF padding=12]4[/cell][cell bg=#14FFFFFF padding=12]The cliffs[/cell][cell padding=12]Rope[/cell][cell padding=12]2[/cell][cell padding=12]The old dock[/cell][/table]]==]

RichText.effects = '[wave]Wave[/wave]  [shake]Shake[/shake]  [tornado radius=4]Tornado[/tornado]  [rainbow]Rainbow[/rainbow]  [pulse]Pulse[/pulse]  [fade length=6]Fading out[/fade]'

RichText.dialogue = {
    '[b]Keeper:[/b] You made it through the storm.[pause=0.5] Few do.',
    '[b]Keeper:[/b] The beacon went dark three nights ago.[pause=0.4] [shake]Something[/shake] is out there.',
    '[b]Keeper:[/b] Take this [img=interface/themes/fantasy/icons/key.png height=36] and [speed=0.4]be careful[/speed]...[pause=0.4] [rainbow]good luck![/rainbow]',
}

function RichText:init(entry)
    RichText.super.init(self, entry)
    self.line = 1
end

-- The fantasy theme adds the font that the markup names, and the icons that `[icon=name]` shows are added for the whole app.
function RichText:enter()
    ui.loadTheme('interface/themes/fantasy/theme.json', 'dark')
    graphics2d.addTextIcon('coin', assets.texture('interface/themes/fantasy/icons/coin.png', {filter = 'nearest'}), {owner = self})
    graphics2d.addTextIcon('confirm', assets.texture('interface/themes/fantasy/icons/star.png', {filter = 'nearest'}), {owner = self})
    self:frame{
        hint = 'Click, tap or focus a link and press Enter to follow it, and rest the pointer on FAQ for its hint. Next line reveals the next line of the dialogue, and Skip shows the rest at once.',
        code = RichText.code,
        focus = 'styles',
        content = {self:columns()},
    }
end

function RichText:report(text)
    self:set('status', {text = text})
end

-- Three columns whose last cards stretch to one line: the styles over the effects, the blocks, and the typewriter over the fill alignment.
function RichText:columns()
    return layout.columns{
        ui.column{grow = 2, gap = 24, align = 'stretch',
            layout.section('Styles, links, hints, images and icons', {
                ui.richText{id = 'styles', text = RichText.styles, onLink = function(event)
                    self.followed = true
                    self:report('Followed the link "' .. event.link .. '".')
                end, onLinkHover = function(event)
                    -- A finger leaves the link as it lifts, so the line of a link that it followed stays until the next one.
                    if event.hovered or not self.followed then
                        self:report(string.format('%s the link "%s".', event.hovered and 'Hovered' or 'Left', event.link))
                    end
                    self.followed = false
                end},
            }),
            layout.section('Effects', {grow = 1, ui.richText{text = RichText.effects, font = 'heading'}}),
        },
        layout.section('Lists, rules and tables', {grow = 1, align = 'stretch', ui.richText{text = RichText.blocks, align = 'stretch'}}),
        ui.column{grow = 1, gap = 24, align = 'stretch',
            layout.section('Typewriter reveal', {
                ui.richText{id = 'dialogue', text = RichText.dialogue[1], revealSpeed = 30, font = 'heading'},
                ui.row{wrap = true, gap = 12,
                    ui.button{id = 'next', text = 'Next line', variant = 'primary', onClick = function(event)
                        self.line = self.line % #RichText.dialogue + 1
                        event.gui:set('dialogue', {text = RichText.dialogue[self.line], visibleCharacters = 0})
                        self:report('The dialogue shows line ' .. self.line .. '.')
                    end},
                    ui.button{text = 'Skip', onClick = function(event)
                        event.gui:set('dialogue', {visibleCharacters = -1})
                    end},
                },
            }),
            layout.section('Fill alignment', {grow = 1,
                ui.richText{text = 'Fill stretches the spaces of every wrapped line to both edges, except the last line of the paragraph, which stays at the start like the text of a book.', textAlign = 'fill'},
            }),
        },
    }
end

return RichText
