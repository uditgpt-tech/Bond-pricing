#ifndef YUBI_BOND_ENGINE_HPP
#define YUBI_BOND_ENGINE_HPP

#include <cstdint>
#include <string>
#include "date.hpp"
#include "day_count.hpp"

namespace yubi {

struct BondSpec {
    std::string bond_id;
    Date issue_date;
    Date maturity_date;
    long double face_value;
    long double coupon_rate;
    int32_t frequency;
    DayCountConvention convention;
};

struct PricingResult {
    std::string bond_id;
    long double clean_price;
    long double accrued_interest;
    long double dirty_price;
    long double macaulay_duration;
    long double modified_duration;
    long double convexity;
    long double dv01;
    long double price_elasticity_of_demand;
};

// Deterministically evaluate Dirty Price, Accrued Interest, Clean Price,
// Macaulay/Modified Duration, Convexity, DV01, and Price Elasticity of Demand (PED).
PricingResult price_bond(
    const BondSpec& bond,
    const Date& settlement_date,
    long double ytm
);

}  // namespace yubi

#endif  // YUBI_BOND_ENGINE_HPP
