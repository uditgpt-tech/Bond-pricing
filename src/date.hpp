#ifndef YUBI_DATE_HPP
#define YUBI_DATE_HPP

#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace yubi {

struct Date {
    int32_t year;
    int32_t month;
    int32_t day;

    static bool is_leap_year(int32_t y) noexcept {
        return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
    }

    static int32_t days_in_month(int32_t y, int32_t m) {
        static const int32_t kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (m < 1 || m > 12) {
            throw std::invalid_argument("Month out of range [1, 12]");
        }
        if (m == 2 && is_leap_year(y)) {
            return 29;
        }
        return kDays[m - 1];
    }

    static Date make(int32_t y, int32_t m, int32_t d) {
        int32_t dim = days_in_month(y, m);
        if (d < 1 || d > dim) {
            throw std::invalid_argument("Day out of range for given month/year");
        }
        return Date{y, m, d};
    }

    static Date parse_iso(const std::string& s) {
        if (s.size() != 10 || s[4] != '-' || s[7] != '-') {
            throw std::invalid_argument("Invalid ISO date format (expected YYYY-MM-DD): " + s);
        }
        int32_t y = std::stoi(s.substr(0, 4));
        int32_t m = std::stoi(s.substr(5, 2));
        int32_t d = std::stoi(s.substr(8, 2));
        return make(y, m, d);
    }

    // Howard Hinnant's civil-to-days algorithm (days since 1970-01-01).
    int64_t to_serial_days() const noexcept {
        int64_t y = static_cast<int64_t>(year) - (month <= 2 ? 1 : 0);
        int64_t m = static_cast<int64_t>(month);
        int64_t d = static_cast<int64_t>(day);
        int64_t era = (y >= 0 ? y : y - 399) / 400;
        int64_t yoe = y - era * 400;
        int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
        int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
        return era * 146097 + doe - 719468;
    }

    static int64_t days_between(const Date& start, const Date& end) noexcept {
        return end.to_serial_days() - start.to_serial_days();
    }

    Date add_months(int32_t delta_months) const {
        int64_t total_months = static_cast<int64_t>(year) * 12 + (month - 1) + delta_months;
        int64_t new_year_64 = total_months / 12;
        int64_t rem = total_months % 12;
        if (rem < 0) {
            rem += 12;
            --new_year_64;
        }
        int32_t new_year = static_cast<int32_t>(new_year_64);
        int32_t new_month = static_cast<int32_t>(rem) + 1;
        int32_t max_day = days_in_month(new_year, new_month);
        int32_t clamped_day = day < max_day ? day : max_day;
        return Date{new_year, new_month, clamped_day};
    }

    std::string to_string() const {
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
        return std::string(buf);
    }

    bool operator==(const Date& o) const noexcept {
        return year == o.year && month == o.month && day == o.day;
    }
    bool operator!=(const Date& o) const noexcept { return !(*this == o); }
    bool operator<(const Date& o) const noexcept {
        if (year != o.year) return year < o.year;
        if (month != o.month) return month < o.month;
        return day < o.day;
    }
    bool operator<=(const Date& o) const noexcept { return *this < o || *this == o; }
    bool operator>(const Date& o) const noexcept { return o < *this; }
    bool operator>=(const Date& o) const noexcept { return !(*this < o); }
};

}  // namespace yubi

#endif  // YUBI_DATE_HPP
