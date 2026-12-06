#ifndef YUBI_DAY_COUNT_HPP
#define YUBI_DAY_COUNT_HPP

#include <string>
#include "date.hpp"

namespace yubi {

enum class DayCountConvention {
    ACT_360,
    ACT_365F,
    THIRTY_360,
    THIRTY_E_360,
    ACT_ACT_ISDA
};

DayCountConvention parse_convention(const std::string& name);
std::string to_string(DayCountConvention conv);

// Compute exact year fraction using 80-bit extended precision (long double).
long double year_fraction(const Date& start, const Date& end, DayCountConvention convention);

}  // namespace yubi

#endif  // YUBI_DAY_COUNT_HPP
