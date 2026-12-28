-- What a player tells the others as it meets them, its livery and its name, which every match checks before it takes them.
local Profile = {liveries = 6, nameSize = 24}

-- Returns the livery of a bot, so the planes of neighbor slots look different.
function Profile.liveryOf(slot)
    return 1 + slot * 5 % Profile.liveries
end

function Profile.pack(profile)
    return string.pack('<c1Bs1', 'N', profile.livery, profile.name)
end

-- Returns the livery and the name of a message, or nothing when it is no such message.
function Profile.unpack(data)
    local read, kind, livery, name = pcall(string.unpack, '<c1Bs1', data)
    if read and kind == 'N' and livery >= 1 and livery <= Profile.liveries and #name <= Profile.nameSize and utf8.len(name) then
        return {livery = livery, name = name}
    end
end

return Profile
