#ifndef YUBI_SCHEDULE_HPP
#define YUBI_SCHEDULE_HPP

#include <cstdint>
#include <vector>
#include "date.hpp"
#include "day_count.hpp"

namespace yubi {

struct CashFlow {
    Date accrual_start;
    Date payment_date;
    long double coupon_amount;
    long double principal_amount;

    long double total_amount() const noexcept {
        return coupon_amount + principal_amount;
    }
};

// Generate backward-rolled coupon & principal cash-flow schedule.
// Supports regular periods and pro-rated initial stub periods.
std::vector<CashFlow> generate_schedule(
    const Date& issue_date,
    const Date& maturity_date,
    long double face_value,
    long double coupon_rate,
    int32_t frequency,
    DayCountConvention convention
);

}  // namespace yubi

#endif  // YUBI_SCHEDULE_HPP
