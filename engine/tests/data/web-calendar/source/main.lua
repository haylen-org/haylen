-- The app of the calendar check of the web: it logs the day that starts the weeks and the clock of a few languages, which `haylen engine test --target web` reads in a browser that tells the week of `Intl.Locale` and in one that does not.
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

log.info('The calendar check is ready.')
