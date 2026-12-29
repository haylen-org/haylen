-- The fake sign-in of an SDK: the person picks an account in a native sheet, which is a screen of the plugin that covers the app, the account comes back with a token, the device keeps it as the current user, and signing out forgets it. The native part tells the app of every change with "userChanged", which the account card follows.
local haylen = require('haylen')
local ui = require('haylen.ui')

local DemoTest = require('categories.plugins.demo-test')
local demo = require('native-demo')

local SignIn = haylen.class('SignIn', DemoTest)

SignIn.code = [[
local account, message = demo.signInAsync():await()
demo.on('userChanged', function(user) print(user and user.name) end)
local current = demo.currentUserAsync():await()
demo.signOutAsync():await()]]

function SignIn:enter()
    self:frame{
        hint = 'Sign in with an account or cancel, check the current user, then sign out.',
        focus = 'signIn',
        checksEmpty = 'Sign in or check the current user to see what the device keeps.',
        controls = {
            ui.button{id = 'signIn', text = 'Sign in', variant = 'primary', onClick = function() self:signIn() end},
            ui.button{id = 'current', text = 'Check the current user', onClick = function() self:current() end},
            ui.button{id = 'signOut', text = 'Sign out', onClick = function() self:signOut() end},
            ui.label{text = 'The accounts are fake, and no password or network takes part.', color = 'textMuted', font = 'caption'},
        },
        showcase = {
            ui.card{grow = 1, align = 'stretch', gap = 16, justify = 'center',
                ui.stack{align = 'center',
                    ui.avatar{id = 'avatar', size = 112, visible = false},
                    ui.icon{id = 'nobody', image = 'plugins/person.svg', size = 112, color = 'textMuted'},
                },
                ui.label{id = 'accountName', text = 'Not signed in', font = 'heading', textAlign = 'center', align = 'stretch'},
                ui.label{id = 'accountEmail', text = 'Sign in to pick one of the accounts of the device.', color = 'textMuted', textAlign = 'center', align = 'stretch'},
                ui.statusIndicator{id = 'accountState', text = 'Signed out', tone = 'information', align = 'center'},
            },
        },
    }
    if self.native then
        self.connection = demo.on('userChanged', function(user)
            self:showAccount(user)
            self.results:set('changed', 'pass', 'The event "userChanged" follows the account', user and string.format('Signed in as "%s".', user.name) or 'Signed out.')
        end)
        haylen.spawn(function()
            self:showAccount(demo.currentUserAsync():await())
        end, {owner = self})
    end
end

function SignIn:exit()
    if self.connection then
        self.connection:disconnect()
    end
    SignIn.super.exit(self)
end

function SignIn:showAccount(account)
    self:set('avatar', {name = account and account.name or '', visible = account ~= nil})
    self:set('nobody', {visible = account == nil})
    self:set('accountName', {text = account and account.name or 'Not signed in'})
    self:set('accountEmail', {text = account and account.email or 'Sign in to pick one of the accounts of the device.'})
    self:set('accountState', {text = account and 'Signed in on this device' or 'Signed out', tone = account and 'success' or 'information'})
end

function SignIn:signIn()
    self:act(function()
        local name = 'The sign-in answers with an account'
        self.results:set('signIn', 'waiting', name, 'The sign-in sheet shows. Pick an account or cancel.')
        local account, _, failure = demo.signInAsync():await()
        if failure and failure.code == 'cancelled' then
            self.results:set('signIn', 'pass', name, 'The person cancelled, and the call failed with the code "cancelled".')
            return
        end
        if failure then
            self.results:failure('signIn', name, failure)
            return
        end
        self:showAccount(account)
        self.results:set('signIn', 'pass', name, string.format('%s signed in "%s" with a token of %d characters.', account.language, account.name, #account.token))
    end)
end

function SignIn:current()
    self:act(function()
        local name = 'The device keeps the current user'
        local account, _, failure = demo.currentUserAsync():await()
        if failure then
            self.results:failure('current', name, failure)
            return
        end
        self:showAccount(account)
        self.results:set('current', 'pass', name, account and string.format('The current user is "%s".', account.name) or 'Nobody is signed in.')
    end)
end

function SignIn:signOut()
    self:act(function()
        local name = 'Signing out forgets the account'
        local _, _, failure = demo.signOutAsync():await()
        if failure then
            self.results:failure('signOut', name, failure)
            return
        end
        local account = demo.currentUserAsync():await()
        self:showAccount(account)
        self.results:set('signOut', account == nil and 'pass' or 'fail', name, account == nil and 'Nobody is signed in anymore.' or 'The account stayed after signing out.')
    end)
end

return SignIn
