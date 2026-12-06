#include "bond_engine.hpp"
#include "day_count.hpp"
#include "schedule.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace yubi {

namespace {

// Neumaier compensated summation to prevent floating-point drift on long schedules.
struct NeumaierSum {
    long double sum = 0.0L;
    long double c = 0.0L;

    void add(long double value) noexcept {
        long double t = sum + value;
        if (std::fabs(sum) >= std::fabs(value)) {
            c += (sum - t) + value;
        } else {
            c += (value - t) + sum;
        }
        sum = t;
    }

    long double total() const noexcept {
        return sum + c;
    }
};

long double discount_factor(long double ytm, long double t, int32_t frequency) {
    long double freq = static_cast<long double>(frequency);
    long double y_per_period = ytm / freq;
    if (1.0L + y_per_period <= 0.0L) {
        throw std::invalid_argument("Yield leads to non-positive discounting base (1 + ytm/freq <= 0).");
    }
    if (t == 0.0L || y_per_period == 0.0L) {
        return 1.0L;
    }
    long double exponent = t * freq;
    return std::exp(-exponent * std::log1p(y_per_period));
}

}  // namespace

DayCountConvention parse_convention(const std::string& name) {
    if (name == "ACT/360") return DayCountConvention::ACT_360;
    if (name == "ACT/365F") return DayCountConvention::ACT_365F;
    if (name == "30/360") return DayCountConvention::THIRTY_360;
    if (name == "30E/360") return DayCountConvention::THIRTY_E_360;
    if (name == "ACT/ACT-ISDA") return DayCountConvention::ACT_ACT_ISDA;
    throw std::invalid_argument("Unsupported day-count convention: " + name);
}

std::string to_string(DayCountConvention conv) {
    switch (conv) {
        case DayCountConvention::ACT_360: return "ACT/360";
        case DayCountConvention::ACT_365F: return "ACT/365F";
        case DayCountConvention::THIRTY_360: return "30/360";
        case DayCountConvention::THIRTY_E_360: return "30E/360";
        case DayCountConvention::ACT_ACT_ISDA: return "ACT/ACT-ISDA";
    }
    throw std::invalid_argument("Unknown DayCountConvention enum value");
}

long double year_fraction(const Date& start, const Date& end, DayCountConvention convention) {
    if (end == start) {
        return 0.0L;
    }
    if (end < start) {
        return -year_fraction(end, start, convention);
    }

    switch (convention) {
        case DayCountConvention::ACT_360:
            return static_cast<long double>(Date::days_between(start, end)) / 360.0L;

        case DayCountConvention::ACT_365F:
            return static_cast<long double>(Date::days_between(start, end)) / 365.0L;

        case DayCountConvention::THIRTY_360: {
            int32_t d1 = std::min(start.day, 30);
            int32_t d2 = (end.day == 31 && d1 == 30) ? 30 : end.day;
            int64_t days = 360LL * (end.year - start.year)
                         + 30LL * (end.month - start.month)
                         + (d2 - d1);
            return static_cast<long double>(days) / 360.0L;
        }

        case DayCountConvention::THIRTY_E_360: {
            int32_t d1 = std::min(start.day, 30);
            int32_t d2 = std::min(end.day, 30);
            int64_t days = 360LL * (end.year - start.year)
                         + 30LL * (end.month - start.month)
                         + (d2 - d1);
            return static_cast<long double>(days) / 360.0L;
        }

        case DayCountConvention::ACT_ACT_ISDA: {
            if (start.year == end.year) {
                long double denom = Date::is_leap_year(start.year) ? 366.0L : 365.0L;
                return static_cast<long double>(Date::days_between(start, end)) / denom;
            }
            NeumaierSum total;
            Date end_of_start_year = Date::make(start.year + 1, 1, 1);
            long double denom_start = Date::is_leap_year(start.year) ? 366.0L : 365.0L;
            total.add(static_cast<long double>(Date::days_between(start, end_of_start_year)) / denom_start);

            int32_t full_years = end.year - start.year - 1;
            if (full_years > 0) {
                total.add(static_cast<long double>(full_years));
            }

            Date start_of_end_year = Date::make(end.year, 1, 1);
            long double denom_end = Date::is_leap_year(end.year) ? 366.0L : 365.0L;
            total.add(static_cast<long double>(Date::days_between(start_of_end_year, end)) / denom_end);
            return total.total();
        }
    }
    throw std::invalid_argument("Unsupported DayCountConvention");
}

std::vector<CashFlow> generate_schedule(
    const Date& issue_date,
    const Date& maturity_date,
    long double face_value,
    long double coupon_rate,
    int32_t frequency,
    DayCountConvention convention
) {
    if (maturity_date <= issue_date) {
        throw std::invalid_argument("Maturity date must be strictly after issue date.");
    }
    if (face_value <= 0.0L) {
        throw std::invalid_argument("Face value must be strictly positive.");
    }
    if (coupon_rate < 0.0L) {
        throw std::invalid_argument("Coupon rate cannot be negative.");
    }
    if (frequency != 1 && frequency != 2 && frequency != 4 && frequency != 12) {
        throw std::invalid_argument("Frequency must be 1, 2, 4, or 12.");
    }

    int32_t months_step = 12 / frequency;
    int64_t approx_years = (maturity_date.year - issue_date.year) + 2;
    std::vector<Date> dates;
    dates.reserve(static_cast<std::size_t>(approx_years * frequency));
    dates.push_back(maturity_date);

    bool first_period_is_stub = false;
    int32_t idx = 1;
    while (true) {
        Date prev = maturity_date.add_months(-idx * months_step);
        if (prev <= issue_date) {
            bool is_eom_feb = (issue_date.month == 2 && prev.month == 2
                               && issue_date.day == 29 && prev.day == 28);
            if (prev < issue_date && !is_eom_feb) {
                first_period_is_stub = true;
            }
            dates.push_back(issue_date);
            break;
        }
        dates.push_back(prev);
        ++idx;
    }

    std::reverse(dates.begin(), dates.end());
    long double regular_coupon = (face_value * coupon_rate) / static_cast<long double>(frequency);

    std::vector<CashFlow> flows;
    flows.reserve(dates.size() - 1);
    for (std::size_t i = 1; i < dates.size(); ++i) {
        bool is_first = (i == 1);
        bool is_final = (i == dates.size() - 1);
        long double coupon = regular_coupon;
        if (is_first && first_period_is_stub) {
            long double stub_yf = year_fraction(dates[i - 1], dates[i], convention);
            coupon = face_value * coupon_rate * stub_yf;
        }
        long double principal = is_final ? face_value : 0.0L;
        flows.push_back(CashFlow{dates[i - 1], dates[i], coupon, principal});
    }
    return flows;
}

PricingResult price_bond(
    const BondSpec& bond,
    const Date& settlement_date,
    long double ytm
) {
    if (settlement_date < bond.issue_date || settlement_date >= bond.maturity_date) {
        throw std::invalid_argument("Settlement date must satisfy issue_date <= settlement < maturity_date.");
    }

    std::vector<CashFlow> schedule = generate_schedule(
        bond.issue_date,
        bond.maturity_date,
        bond.face_value,
        bond.coupon_rate,
        bond.frequency,
        bond.convention
    );

    long double freq = static_cast<long double>(bond.frequency);
    long double y_per_period = ytm / freq;
    if (1.0L + y_per_period <= 0.0L) {
        throw std::invalid_argument("Yield leads to non-positive discounting base.");
    }

    NeumaierSum dirty_sum;
    NeumaierSum weighted_time_sum;
    NeumaierSum convexity_acc;
    long double accrued_interest = 0.0L;

    for (const auto& cf : schedule) {
        if (cf.payment_date <= settlement_date) {
            continue;
        }
        if (cf.accrual_start <= settlement_date && settlement_date < cf.payment_date) {
            long double accrued_frac = year_fraction(cf.accrual_start, settlement_date, bond.convention);
            long double period_frac = year_fraction(cf.accrual_start, cf.payment_date, bond.convention);
            if (period_frac > 0.0L) {
                accrued_interest = cf.coupon_amount * (accrued_frac / period_frac);
            }
        }

        long double t = year_fraction(settlement_date, cf.payment_date, bond.convention);
        long double df = discount_factor(ytm, t, bond.frequency);
        long double pv = cf.total_amount() * df;

        dirty_sum.add(pv);
        weighted_time_sum.add(t * pv);
        convexity_acc.add(pv * t * (t + 1.0L / freq));
    }

    long double dirty_price = dirty_sum.total();
    long double clean_price = dirty_price - accrued_interest;
    long double macaulay_duration = weighted_time_sum.total() / dirty_price;
    long double one_plus_y = 1.0L + y_per_period;
    long double modified_duration = macaulay_duration / one_plus_y;
    long double convexity = convexity_acc.total() / (dirty_price * one_plus_y * one_plus_y);
    long double dv01 = modified_duration * dirty_price * 0.0001L;
    long double ped = (ytm != 0.0L) ? (-modified_duration * ytm) : 0.0L;

    return PricingResult{
        bond.bond_id,
        clean_price,
        accrued_interest,
        dirty_price,
        macaulay_duration,
        modified_duration,
        convexity,
        dv01,
        ped
    };
}

}  // namespace yubi
