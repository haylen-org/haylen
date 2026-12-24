-- The building blocks the screens share: the templates of posts, comments, people, stories and the tiles of a grid, what the buttons of a post do, the action sheet that shares a post, the sheet that sends a post to a friend and following with a snackbar that takes an unfollow back.
local tween = require('haylen.tween')
local math2d = require('haylen.math')
local haylen = require('haylen')
local ui = require('haylen.ui')

local Chats = require('chats')
local Photos = require('photos')
local Routes = require('routes')
local Shell = require('shell')
local Social = require('data.social')
local Style = require('style')

local Widgets = {}

Widgets.placeholder = Photos.look('lake-sunrise', 'full')
-- The units on each side of the documents of the faces, which a picture button scales to the size of a face.
Widgets.faceSize = 120
Widgets.postMenu = {
    {id = 'profile', text = 'Go to the profile', image = Shell.icon('home')},
    {id = 'send', text = 'Send to a friend', image = Shell.icon('share')},
    {id = 'save', text = 'Save or unsave', image = Shell.icon('bookmark')},
}
-- The menu of a comment of the person.
Widgets.commentMenu = {{id = 'delete', text = 'Delete comment', image = Shell.icon('trash')}}
-- The buttons under a picture: an icon with its count, flat and close together.
Widgets.countButton = {metrics = {controlPaddingX = Style.space.s, contentSpacing = Style.space.xs}}

-- The template of a post: the author with the place and the time, the caption, the picture or the pages of pictures as rounded prints, and the buttons with the counts of likes and comments. A post on a wide window sits in a card.
function Widgets.post(wide, gallery)
    local space = Style.space
    local gutter = wide and space.l or space.m
    local radius = Style.radius.photo
    local picture
    if gallery then
        picture = ui.carousel{part = 'gallery', aspectRatio = 1, align = 'stretch', arrows = wide, accessibilityLabel = 'Pictures of the post',
            ui.image{part = 'page1', bind = {image = 'page1'}, image = Widgets.placeholder, fit = 'cover', align = 'stretch', radius = radius},
            ui.image{part = 'page2', bind = {image = 'page2'}, image = Widgets.placeholder, fit = 'cover', align = 'stretch', radius = radius},
            ui.image{part = 'page3', bind = {image = 'page3'}, image = Widgets.placeholder, fit = 'cover', align = 'stretch', radius = radius},
        }
    else
        picture = ui.stack{align = 'stretch',
            ui.image{part = 'photo', bind = {image = 'photo'}, image = Widgets.placeholder, fit = 'cover', aspectRatio = 1, align = 'stretch', radius = radius, accessibilityLabel = 'Picture of the post'},
            ui.icon{part = 'pop', image = Shell.icon('heart-filled'), size = 168, color = 'onAccent', align = 'center', accessibilityHidden = true},
        }
    end
    local body = ui.column{gap = 0, padding = wide and {0, 0, space.xs, 0} or {0, 0, space.l, 0},
        ui.row{gap = space.s, padding = {space.s, gutter - space.xs, space.xs, gutter},
            ui.imageButton{part = 'face', bind = {image = 'avatar'}, image = Social.me.avatar, scale = Style.size.avatar / Widgets.faceSize, accessibilityLabel = 'Profile of the author'},
            ui.column{gap = 0, grow = 1,
                ui.button{part = 'author', bind = {text = 'authorName'}, text = '', variant = 'link', align = 'start', height = 40, style = Widgets.nameLink},
                ui.label{part = 'meta', bind = {text = 'metaText'}, font = 'caption', color = 'textMuted', wrap = false},
            },
            ui.menuButton{part = 'more', icon = Shell.icon('more'), iconColor = 'text', variant = 'icon', items = Widgets.postMenu, accessibilityLabel = 'More'},
        },
        ui.label{part = 'caption', bind = {text = 'text'}, text = '', margin = {0, gutter, space.s, gutter}},
        ui.column{padding = {0, gutter}, picture},
        ui.row{gap = 0, padding = {space.xs, gutter - space.s, 0, gutter - space.s},
            ui.button{part = 'like', bind = {icon = 'likeIcon', iconColor = 'likeColor', text = 'likeCountText'}, text = '', icon = Shell.icon('heart'), iconColor = 'text', variant = 'toolbar', style = Widgets.countButton, accessibilityLabel = 'Like'},
            ui.button{part = 'comment', bind = {text = 'commentCountText'}, text = '', icon = Shell.icon('comment'), iconColor = 'text', variant = 'toolbar', style = Widgets.countButton, accessibilityLabel = 'Comments'},
            ui.button{part = 'send', text = 'Share', icon = Shell.icon('share'), iconColor = 'text', variant = 'toolbar', style = Widgets.countButton, accessibilityLabel = 'Share'},
            ui.spacer{grow = 1},
            ui.button{part = 'save', bind = {icon = 'saveIcon'}, icon = Shell.icon('bookmark'), iconColor = 'text', variant = 'icon', accessibilityLabel = 'Save'},
        },
    }
    local template = wide and ui.card{padding = {space.s, 0, 0, 0}, body} or body
    return {template = template, estimatedSize = wide and 900 or 820}
end

-- The name of a person as a link in the color of the text, without the padding of buttons.
Widgets.nameLink = {colors = {accentText = 'text', accentHover = 'text'}, metrics = {controlPaddingX = 0}}

-- Hides the heart that pops over the picture of a post, which `Widgets.popHeart` shows for a moment.
function Widgets.bindPost(list)
    list:setBinder('post', function(cell)
        cell:transform('pop').opacity = 0
    end)
end

function Widgets.popHeart(page, list, post)
    local cell = list:cellOf(post.id)
    if not cell or post.type ~= 'post' then
        return
    end
    local pop = cell:transform('pop')
    tween.fromTo(pop, 0.7, {opacity = 1, scale = math2d.vec2(0.6, 0.6)}, {opacity = 0, scale = math2d.vec2(1.15, 1.15)}, {ease = 'cubicOut', owner = page, reducedMotion = 'skip'})
end

-- What a screen does for the events of a list of posts: likes, saves, comments, menus and sending.
function Widgets.onPostEvent(page, list, event)
    local post = Social.post(event.cell.item)
    local part = event.part
    if part == 'like' then
        if Social.toggleLike(post) then
            Widgets.popHeart(page, list, post)
        end
        list:reload(post.id)
    elseif part == 'save' then
        Widgets.toggleSave(post)
        list:reload(post.id)
    elseif part == 'comment' then
        Shell.open(Routes.post(post))
    elseif part == 'send' then
        Widgets.sharePost(page, post)
    elseif part == 'author' or part == 'face' then
        Widgets.openPerson(post.author)
    elseif part == 'more' then
        if event.item == 'profile' then
            Widgets.openPerson(post.author)
        elseif event.item == 'send' then
            Widgets.askFriend(page, post)
        else
            Widgets.toggleSave(post)
            list:reload(post.id)
        end
    end
end

-- Saves a post or takes it out of the collection, which a snackbar offers to undo. The screens that show the post follow it through "socialChanged".
function Widgets.toggleSave(post)
    if Social.toggleSave(post) then
        Shell.notify('Saved to your collection.')
        return
    end
    Shell.offerUndo('Removed from your collection.', function()
        Social.toggleSave(post)
    end)
end

function Widgets.openPerson(id)
    Shell.open(Routes.profile(id))
end

-- Shows whether the person follows someone in a list of people, once that changed.
function Widgets.showFollow(list, person)
    if list:indexOf(person.id) then
        Widgets.describePerson(person)
        list:reload(person.id)
    end
end

-- Follows a person or stops following them, which a snackbar offers to take back.
function Widgets.toggleFollow(person)
    if Social.toggleFollow(person) then
        return
    end
    Shell.offerUndo('You unfollowed ' .. person.handle .. '.', function()
        if not person.followed then
            Social.toggleFollow(person)
        end
    end)
end

-- Offers the ways to share a post in an action sheet, which points at the share button that opened it on a wide window: sending it to a friend in a chat, or putting its link on the clipboard.
function Widgets.sharePost(page, post, anchor)
    local location = Routes.post(post)
    page.shareSheet = ui.presentAlert{style = 'actionSheet', title = 'Share the post of ' .. post.authorName, anchor = anchor, owner = page,
        actions = {{id = 'send', text = 'Send to a friend'}, {id = 'web', text = 'Copy link'}, {id = 'app', text = 'Copy the link of the app'}, {id = 'cancel', text = 'Cancel', role = 'cancel'}},
        onDismiss = function(event)
            if event.result == 'send' then
                Widgets.askFriend(page, post)
            elseif event.result == 'web' then
                Shell.copy(Routes.webLink(location))
            elseif event.result == 'app' then
                Shell.copy(Routes.link(location))
            end
        end}
end

-- The conversations a post goes to, in a sheet that rests at half the screen and opens to nearly all of it, which hands the chosen conversation back.
local PickFriend = haylen.class('PickFriend', ui.Screen)

function PickFriend:build()
    local space = Style.space
    local items = {}
    for _, conversation in ipairs(Chats.list) do
        items[#items + 1] = {id = conversation.id, text = conversation.name, caption = conversation.handle, image = conversation.avatar, iconColor = false}
    end
    self.friend = items[1].id
    return ui.column{gap = space.m, padding = {space.xs, space.l, space.l, space.l},
        ui.row{gap = space.s,
            ui.button{id = 'cancel', text = 'Cancel', variant = 'link', onClick = function() self.presentation:dismiss() end},
            ui.label{text = 'Send to a friend', font = 'heading', grow = 1, textAlign = 'center'},
            ui.button{id = 'send', text = 'Send', variant = 'primary', onClick = function() self.presentation:dismiss({result = self.friend}) end},
        },
        ui.list{id = 'friendList', grow = 1, items = items, selected = items[1].id, autofocus = true, onSelect = function(event)
            self.friend = event.item
        end},
    }
end

-- Sends a post to the conversation the person picks in a sheet.
function Widgets.askFriend(page, post)
    page.friendSheet = ui.present(PickFriend(), {detents = {'medium', 'large'}, owner = page, onDismiss = function(event)
        if not event.result then
            return
        end
        local conversation = Chats.find(event.result)
        Chats.send(conversation, 'Look at this post', post)
        Shell.notify('Sent to ' .. conversation.name .. '.')
    end})
end

-- The template of a comment: the face, the name with the text, how long ago and the likes. A comment of the person has a menu that deletes it, which a right click, a long press or the menu button opens.
function Widgets.comment(mine)
    local space = Style.space
    local row = ui.row{gap = space.s, padding = {space.s, space.m}, alignItems = 'start',
        ui.avatar{part = 'avatar', bind = {image = 'avatar'}, size = Style.size.avatarSmall},
        ui.column{gap = space.xxs, grow = 1,
            ui.richText{part = 'text', bind = {text = 'markup'}, text = ''},
            ui.row{gap = space.m,
                ui.label{part = 'meta', bind = {text = 'meta'}, font = 'caption', color = 'textMuted'},
                ui.label{part = 'likes', bind = {text = 'likesText'}, font = 'caption', color = 'textMuted'},
            },
        },
    }
    if not mine then
        return {template = row, interactive = false, estimatedSize = 92}
    end
    return {template = ui.contextMenu{part = 'menu', items = Widgets.commentMenu, row}, interactive = true, estimatedSize = 92}
end

-- The template of a person in a list: the face, the handle, the name and the button that follows.
function Widgets.person()
    local space = Style.space
    return {template = ui.row{gap = space.s, padding = {space.xs, space.m},
        ui.avatar{part = 'avatar', bind = {image = 'avatar'}, size = Style.size.avatar},
        ui.column{gap = 0, grow = 1,
            ui.label{part = 'handle', bind = {text = 'handle'}, font = 'button', wrap = false},
            ui.label{part = 'name', bind = {text = 'name'}, font = 'caption', color = 'textMuted', wrap = false},
        },
        ui.button{part = 'follow', bind = {text = 'followText', variant = 'followVariant'}, text = 'Follow', variant = 'primary', height = 48, style = {metrics = {controlPaddingX = space.m}}},
    }, estimatedSize = 80}
end

-- Fills the texts a row of a person binds.
function Widgets.describePerson(person)
    person.type = 'person'
    person.followText = person.followed and 'Following' or 'Follow'
    person.followVariant = person.followed and 'default' or 'primary'
    return person
end

-- The template of a story in the row at the top of the feed: the face inside the ring and the handle.
function Widgets.story()
    local size = Style.size.story
    return {template = ui.column{gap = Style.space.xs, width = size + Style.space.m, padding = {Style.space.xs, 0},
        ui.stack{width = size, height = size, align = 'center',
            ui.image{part = 'ring', bind = {image = 'ring'}, image = 'images/ring.svg', align = 'stretch', accessibilityHidden = true},
            ui.avatar{part = 'avatar', bind = {image = 'avatar'}, size = size - 18, align = 'center'},
            ui.image{part = 'add', bind = {visible = 'mine'}, image = 'images/story-add.svg', width = 40, height = 40, align = 'end', visible = false, accessibilityHidden = true},
        },
        ui.label{part = 'name', bind = {text = 'name'}, font = 'caption', textAlign = 'center', align = 'stretch', wrap = false},
    }}
end

-- The template of a picture in a grid, a small rounded print with a mark on posts of several pictures.
function Widgets.tile()
    return {template = ui.stack{align = 'stretch',
        ui.image{part = 'photo', bind = {image = 'photo', accessibilityLabel = 'caption'}, image = Widgets.placeholder, fit = 'cover', align = 'stretch', radius = Style.radius.tile},
        ui.row{align = 'stretch', alignItems = 'start', padding = Style.space.xs, ui.spacer{grow = 1}, ui.icon{part = 'pages', bind = {visible = 'hasPages'}, image = Shell.icon('image'), size = 28, color = 'onAccent', visible = false}},
    }}
end

-- The items of a grid of pictures for a list of posts.
function Widgets.tiles(posts)
    local items = {}
    for index, post in ipairs(posts) do
        items[index] = {id = post.id, type = 'tile', photo = post.photo, caption = post.text, hasPages = post.pages ~= nil}
    end
    return items
end

return Widgets
