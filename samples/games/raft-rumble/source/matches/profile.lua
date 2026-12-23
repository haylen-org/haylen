-- What a player tells the others as it meets them, its skin and its name, which every match checks before it takes them.
local Profile = {skins = 6, nameSize = 24}

function Profile.pack(profile)
    return string.pack('<c1Bs1', 'N', profile.skin, profile.name)
end

-- Returns the skin and the name of a message, or nothing when it is no such message.
function Profile.unpack(data)
    local read, kind, skin, name = pcall(string.unpack, '<c1Bs1', data)
    if read and kind == 'N' and skin >= 1 and skin <= Profile.skins and #name <= Profile.nameSize and utf8.len(name) then
        return {skin = skin, name = name}
    end
end

return Profile
