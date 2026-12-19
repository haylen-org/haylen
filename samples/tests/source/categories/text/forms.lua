-- Forms that the password and autofill services of the system fill: a sign in, a sign up with a new password, a code that arrives in a message and an address, each a `form` whose fields name what they hold with `contentType`.
local haylen = require('haylen')
local ui = require('haylen.ui')

local Test = require('harness.test')
local layout = require('categories.interface.layout')

local Forms = haylen.class('Forms', Test)

Forms.code = [[
ui.form{onSubmit = function(event) signIn() end,
    ui.textField{keyboard = 'email', contentType = 'username', returnKey = 'next'},
    ui.secretField{contentType = 'password', returnKey = 'go'},
}
ui.secretField{contentType = 'newPassword'}
ui.textField{keyboard = 'number', contentType = 'oneTimeCode', maxLength = 6}]]

-- The forms of the test, each with its fields: the label, the content type, the keyboard and the return key of each field.
Forms.forms = {
    {id = 'signIn', title = 'Sign in', fields = {
        {label = 'Email', contentType = 'username', keyboard = 'email', returnKey = 'next'},
        {label = 'Password', contentType = 'password', secret = true, returnKey = 'go'},
    }},
    {id = 'signUp', title = 'Sign up with a new password', fields = {
        {label = 'Name', contentType = 'name', returnKey = 'next', autocapitalize = 'words'},
        {label = 'Email', contentType = 'username', keyboard = 'email', returnKey = 'next'},
        {label = 'New password', contentType = 'newPassword', secret = true, returnKey = 'send'},
    }},
    {id = 'code', title = 'Code from a message', fields = {
        {label = 'Six digits', contentType = 'oneTimeCode', keyboard = 'number', returnKey = 'done', maxLength = 6},
    }},
    {id = 'address', title = 'Address', fields = {
        {label = 'Street', contentType = 'streetAddress', returnKey = 'next', autocapitalize = 'words'},
        {label = 'Postal code', contentType = 'postalCode', returnKey = 'next', autocapitalize = 'characters'},
        {label = 'City', contentType = 'city', returnKey = 'next', autocapitalize = 'words'},
        {label = 'Country', contentType = 'country', returnKey = 'done', autocapitalize = 'words'},
    }},
}

function Forms:enter()
    self:frame{
        hint = 'Phones, tablets and browsers offer saved passwords, a strong new password, the code of a message and the address of the person over these fields. Submitting a form lets the system keep what its fields hold.',
        code = Forms.code,
        focus = 'signIn-1',
        content = {self:columns()},
    }
end

-- The fields of a form, each in a form field that names its content type.
function Forms:fields(form)
    local nodes = {}
    for index, field in ipairs(form.fields) do
        local properties = {id = form.id .. '-' .. index, contentType = field.contentType, returnKey = field.returnKey, autocapitalize = field.autocapitalize, maxLength = field.maxLength}
        local node
        if field.secret then
            node = ui.secretField(properties)
        else
            properties.keyboard = field.keyboard
            node = ui.textField(properties)
        end
        nodes[index] = ui.formField{label = field.label, help = 'Content type "' .. field.contentType .. '"', node}
    end
    return nodes
end

function Forms:section(form)
    local fields = self:fields(form)
    fields.gap = 16
    fields.onSubmit = function()
        self:set('status', {text = string.format('The form "%s" was submitted, so the system may offer to keep what it holds.', form.title)})
    end
    return layout.section(form.title, {ui.form(fields)})
end

function Forms:columns()
    return layout.columns{
        ui.column{grow = 1, gap = 24, self:section(Forms.forms[1]), self:section(Forms.forms[3])},
        ui.column{grow = 1, gap = 24, self:section(Forms.forms[2])},
        ui.column{grow = 1, gap = 24, self:section(Forms.forms[4])},
    }
end

return Forms
