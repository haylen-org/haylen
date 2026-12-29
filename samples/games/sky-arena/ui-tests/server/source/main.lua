-- The lobbies where the pilots of the UI tests meet, on the ports that the server of the game takes. A duel then goes on between the two apps alone.
local net = require('haylen.net')

local Meeting = {sockets = net.newWebSocketServer({port = 7400}), session = net.newUdpSession({role = 'server', port = 7401})}

Meeting.lobbies = net.newLobbyServer({maxMembers = 8})
Meeting.lobbies:addPeer(Meeting.sockets:addPeer())
Meeting.lobbies:addPeer(Meeting.session:addPeer())
