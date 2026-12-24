-- The app of the calendar check of the web: it logs the day that starts the weeks and the clock of a few languages, and the numbers and names that a browser alone writes in another way than its language, which `haylen engine test --target web` reads in a browser that tells the week of `Intl.Locale` and in one that does not.
local log = require('haylen.log')
local localization = require('haylen.localization')

local CalendarCheck = {}

-- German starts its weeks on Monday, American English on Sunday and the Arabic of Egypt on Saturday.
CalendarCheck.languages = {'de', 'en-US', 'ar-EG'}

function CalendarCheck.report(language)
    local firstDay = localization.firstDay({language = language})
    local hourCycle = localization.hourCycle({language = language})
    log.info(string.format('The calendar check reads the first day %s and the clock %s for "%s".', firstDay, hourCycle, language))
end

for _, language in ipairs(CalendarCheck.languages) do
    CalendarCheck.report(language)
end

-- Spanish groups the thousands only from five digits up, a number that rounds to zero carries no sign, and a compact number keeps its digits under a minimum of none.
local thousands = localization.formatNumber(1234, {language = 'es'}) .. ' ' .. localization.formatNumber(12345, {language = 'es'})
local zero = localization.formatNumber(-0.4, {maximumFractionDigits = 0, language = 'en'})
local compact = localization.formatNumber(1234, {style = 'compact', minimumFractionDigits = 0, language = 'en'})
log.info(string.format('The calendar check writes the numbers %s, %s and %s.', thousands, zero, compact))

-- A calendar names a Greek month in its own form, not in the one it takes inside a date.
local month = localization.monthNames({language = 'el'})[3]
log.info(string.format('The calendar check names the month %s.', month))

log.info('The calendar check is ready.')
