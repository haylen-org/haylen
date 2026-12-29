package dev.haylen;

import android.icu.math.BigDecimal;
import android.icu.text.CompactDecimalFormat;
import android.icu.text.DateFormat;
import android.icu.text.DateFormatSymbols;
import android.icu.text.DateTimePatternGenerator;
import android.icu.text.DecimalFormat;
import android.icu.text.ListFormatter;
import android.icu.text.NumberFormat;
import android.icu.util.Currency;
import android.icu.util.GregorianCalendar;
import android.icu.util.TimeZone;
import android.icu.util.ULocale;
import android.os.Build;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import org.json.JSONArray;
import org.json.JSONException;

// The formatter of numbers, dates and lists of the system, which `android::Formatter` of the native side calls through the ICU of Android in the Gregorian calendar. Text crosses as UTF-8 bytes, and every language is a tag of BCP 47.
final class HaylenFormatter {
    // The styles of numbers of `haylen.localization.Formatter`.
    private static final int PERCENT = 1;
    private static final int CURRENCY = 2;
    private static final int COMPACT = 3;

    // The parts of a moment of `haylen.localization.Formatter`.
    private static final int DATE = 0;
    private static final int TIME = 1;

    private HaylenFormatter() {}

    // Called from the frame thread of the engine, whose fraction digits are -1 where the style decides them, whose currency also sets the fraction digits of an amount, and whose number needs the grouping digits before its first group mark to take one, which `choosesGroupingDigits` allows.
    static byte[] formatNumber(byte[] language, double value, int style, int minimum, int maximum, byte[] currency, boolean grouping, int groupingDigits) {
        ULocale locale = toLocale(language);
        NumberFormat format;
        if (style == COMPACT) {
            format = CompactDecimalFormat.getInstance(locale, CompactDecimalFormat.CompactStyle.SHORT);
        } else if (style == PERCENT) {
            format = NumberFormat.getPercentInstance(locale);
        } else if (style == CURRENCY) {
            format = NumberFormat.getCurrencyInstance(locale);
            format.setCurrency(Currency.getInstance(new String(currency, StandardCharsets.UTF_8)));
        } else {
            format = NumberFormat.getNumberInstance(locale);
        }

        format.setGroupingUsed(grouping);
        format.setRoundingMode(BigDecimal.ROUND_HALF_UP);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            ((DecimalFormat) format).setMinimumGroupingDigits(groupingDigits);
        }

        if (minimum >= 0) {
            format.setMinimumFractionDigits(minimum);
        }

        if (maximum >= 0) {
            format.setMaximumFractionDigits(maximum);
        }

        // ICU writes a number that rounds to zero from below as "-0", which reads as no number to people.
        String text = format.format(value);
        if (value <= 0.0 && text.equals(format.format(-0.0))) {
            text = format.format(0.0);
        }

        return toBytes(text);
    }

    // Called from the frame thread of the engine, whose date style runs from 0 for the short style to 3 for the full one, and whose moment is in the zone of the device or at a fixed offset in seconds.
    static byte[] formatDate(byte[] language, long seconds, int parts, int dateStyle, boolean offset, int offsetSeconds) {
        ULocale locale = toLocale(language);
        TimeZone zone = offset ? TimeZone.getTimeZone(toZone(offsetSeconds)) : TimeZone.getDefault();
        int date = parts == TIME ? DateFormat.NONE : DateFormat.SHORT - dateStyle;
        int time = parts == DATE ? DateFormat.NONE : DateFormat.SHORT;
        DateFormat format = DateFormat.getDateTimeInstance(new GregorianCalendar(zone, locale), date, time, locale);
        return toBytes(format.format(new Date(seconds * 1000L)));
    }

    // Called from the frame thread of the engine with the items as a JSON array, joined with "and", or with "or" where `joinsWithOr` allows it.
    static byte[] formatList(byte[] language, byte[] items, boolean or) throws JSONException {
        ULocale locale = toLocale(language);
        JSONArray array = new JSONArray(new String(items, StandardCharsets.UTF_8));
        List<String> texts = new ArrayList<>(array.length());
        for (int index = 0; index < array.length(); ++index) {
            texts.add(array.getString(index));
        }

        ListFormatter format = or ? orFormatter(locale) : ListFormatter.getInstance(locale);
        return toBytes(format.format(texts));
    }

    // Called once by the native side, which joins lists with "or" through the formatter of the CLDR on an Android older than 13.
    static boolean joinsWithOr() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU;
    }

    // Called once by the native side, which writes the numbers of a language that keeps 1234 whole through the formatter of the CLDR on an Android older than 12.
    static boolean choosesGroupingDigits() {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.S;
    }

    // Called from the frame thread of the engine, which hears the first day of the week, from 0 for Sunday, and 1 for a clock of 24 hours or 0 for one of 12.
    static int[] calendar(byte[] language) {
        ULocale locale = toLocale(language);
        int firstDay = new GregorianCalendar(locale).getFirstDayOfWeek() - 1;
        String hour = DateTimePatternGenerator.getInstance(locale).getBestPattern("j");
        boolean twentyFour = hour.indexOf('H') >= 0 || hour.indexOf('k') >= 0;
        return new int[] {firstDay, twentyFour ? 1 : 0};
    }

    // Called from the frame thread of the engine with a month from 0 for January.
    static byte[] monthName(byte[] language, int month, boolean wide) {
        DateFormatSymbols symbols = new DateFormatSymbols(new GregorianCalendar(), toLocale(language));
        return toBytes(symbols.getMonths(DateFormatSymbols.STANDALONE, wide ? DateFormatSymbols.WIDE : DateFormatSymbols.ABBREVIATED)[month]);
    }

    // Called from the frame thread of the engine with a day from 0 for Sunday, while the days of ICU count from 1 for Sunday.
    static byte[] dayName(byte[] language, int day, boolean wide) {
        DateFormatSymbols symbols = new DateFormatSymbols(new GregorianCalendar(), toLocale(language));
        return toBytes(symbols.getWeekdays(DateFormatSymbols.STANDALONE, wide ? DateFormatSymbols.WIDE : DateFormatSymbols.ABBREVIATED)[day + 1]);
    }

    // Called from the frame thread of the engine with 0 for the morning and 1 for the afternoon.
    static byte[] dayPeriodName(byte[] language, int period) {
        DateFormatSymbols symbols = new DateFormatSymbols(new GregorianCalendar(), toLocale(language));
        return toBytes(symbols.getAmPmStrings()[period]);
    }

    private static ListFormatter orFormatter(ULocale locale) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
            throw new UnsupportedOperationException("Android joins lists with \"or\" from Android 13.");
        }

        return ListFormatter.getInstance(locale, ListFormatter.Type.OR, ListFormatter.Width.WIDE);
    }

    private static ULocale toLocale(byte[] language) {
        return ULocale.forLanguageTag(new String(language, StandardCharsets.UTF_8));
    }

    // The ICU of Android offers no class for a zone at a fixed offset, and takes the offset in the name of the zone.
    private static String toZone(int offsetSeconds) {
        int seconds = Math.abs(offsetSeconds);
        return String.format(Locale.ROOT, "GMT%s%02d:%02d:%02d", offsetSeconds < 0 ? "-" : "+", seconds / 3600, seconds / 60 % 60, seconds % 60);
    }

    private static byte[] toBytes(String text) {
        return text.getBytes(StandardCharsets.UTF_8);
    }
}
