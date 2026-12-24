#include "haylen/core/DateTime.hpp"

#include "varn/datetime/Datetime.h"

namespace haylen::core {

// The calendar is the one of Varn, which the scripts of an app count with too.
struct DateTime::Calendar {
    using Moment = varn::datetime::Datetime;

    static Moment open(const DateTime& moment) {
        return Moment::fromMillis(moment.milliseconds);
    }

    static DateTime close(const Moment& moment) {
        return DateTime(moment.millis());
    }

    static Moment::Delta toDelta(const Delta& delta) noexcept {
        return {.years = delta.years, .months = delta.months, .weeks = delta.weeks, .days = delta.days, .hours = delta.hours, .minutes = delta.minutes, .seconds = delta.seconds, .millis = delta.millis};
    }

    static Moment::Unit toUnit(Unit unit) noexcept {
        switch (unit) {
        case Unit::Millis:
            return Moment::Unit::Millis;
        case Unit::Second:
            return Moment::Unit::Second;
        case Unit::Minute:
            return Moment::Unit::Minute;
        case Unit::Hour:
            return Moment::Unit::Hour;
        case Unit::Day:
            return Moment::Unit::Day;
        case Unit::Week:
            return Moment::Unit::Week;
        case Unit::Month:
            return Moment::Unit::Month;
        case Unit::Year:
            break;
        }

        return Moment::Unit::Year;
    }
};

DateTime DateTime::now() {
    return Calendar::close(Calendar::Moment::now());
}

DateTime DateTime::fromTime(std::chrono::system_clock::time_point time) {
    return fromMillis(std::chrono::floor<std::chrono::milliseconds>(time).time_since_epoch().count());
}

DateTime DateTime::fromMillis(std::int64_t millis) {
    return Calendar::close(Calendar::Moment::fromMillis(millis));
}

DateTime DateTime::fromSeconds(std::int64_t seconds) {
    return DateTime().add({.seconds = seconds});
}

DateTime DateTime::fromFields(const Fields& fields) {
    return Calendar::close(Calendar::Moment::fromFields({.year = fields.year, .month = fields.month, .day = fields.day, .hour = fields.hour, .minute = fields.minute, .second = fields.second, .millis = fields.millis, .offset = fields.offset}));
}

DateTime DateTime::parse(std::string_view text) {
    return Calendar::close(Calendar::Moment::parse(text));
}

std::chrono::system_clock::time_point DateTime::getTime() const noexcept {
    return std::chrono::system_clock::time_point(std::chrono::milliseconds(milliseconds));
}

std::int64_t DateTime::getSeconds() const noexcept {
    return std::chrono::floor<std::chrono::seconds>(std::chrono::milliseconds(milliseconds)).count();
}

DateTime::Fields DateTime::getFields(int offset) const {
    const Calendar::Moment::Fields fields = Calendar::open(*this).fields(offset);
    return {.year = static_cast<int>(fields.year), .month = static_cast<int>(fields.month), .day = static_cast<int>(fields.day), .hour = static_cast<int>(fields.hour), .minute = static_cast<int>(fields.minute), .second = static_cast<int>(fields.second), .millis = static_cast<int>(fields.millis), .offset = offset, .weekday = static_cast<int>(fields.weekday), .yearDay = static_cast<int>(fields.yearday)};
}

bool DateTime::isLeapYear() const {
    return Calendar::open(*this).isLeapYear();
}

int DateTime::getDaysInMonth() const {
    return Calendar::open(*this).daysInMonth();
}

std::string DateTime::toIso(int offset) const {
    return Calendar::open(*this).iso(offset);
}

std::string DateTime::format(const std::string& pattern, int offset) const {
    return Calendar::open(*this).format(pattern, offset);
}

DateTime DateTime::add(const Delta& delta) const {
    return Calendar::close(Calendar::open(*this).add(Calendar::toDelta(delta)));
}

DateTime DateTime::subtract(const Delta& delta) const {
    return Calendar::close(Calendar::open(*this).subtract(Calendar::toDelta(delta)));
}

std::int64_t DateTime::since(const DateTime& other, Unit unit) const {
    return Calendar::open(*this).diffIn(Calendar::open(other), Calendar::toUnit(unit));
}

DateTime DateTime::startOf(Unit unit) const {
    return Calendar::close(Calendar::open(*this).startOf(Calendar::toUnit(unit)));
}

DateTime DateTime::endOf(Unit unit) const {
    return Calendar::close(Calendar::open(*this).endOf(Calendar::toUnit(unit)));
}

} // namespace haylen::core
