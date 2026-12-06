#include "bond_engine.hpp"
#include "date.hpp"
#include "day_count.hpp"
#include "schedule.hpp"

#include <cmath>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int g_tests_run = 0;

void require(bool cond, const std::string& msg) {
    if (!cond) {
        throw std::runtime_error("Assertion failed: " + msg);
    }
}

template <typename Fn>
void require_throws(Fn&& fn, const std::string& msg) {
    bool threw = false;
    try {
        fn();
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    if (!threw) {
        throw std::runtime_error("Expected std::invalid_argument: " + msg);
    }
}

void run_test(const std::string& name, void (*fn)()) {
    fn();
    ++g_tests_run;
    std::cout << "[PASS] " << name << "\n";
}

void test_clean_dirty_accrued_parity() {
    const std::vector<yubi::DayCountConvention> conventions = {
        yubi::DayCountConvention::ACT_360,
        yubi::DayCountConvention::ACT_365F,
        yubi::DayCountConvention::THIRTY_360,
        yubi::DayCountConvention::THIRTY_E_360,
        yubi::DayCountConvention::ACT_ACT_ISDA
    };

    for (auto conv : conventions) {
        yubi::BondSpec bond{
            "PARITY-" + yubi::to_string(conv),
            yubi::Date::make(2024, 1, 15),
            yubi::Date::make(2029, 1, 15),
            1000.0L,
            0.08L,
            2,
            conv
        };
        auto res = yubi::price_bond(bond, yubi::Date::make(2026, 4, 10), 0.075L);
        long double diff = std::fabs(res.dirty_price - (res.clean_price + res.accrued_interest));
        require(diff <= 1e-12L, "Clean + Accrued == Dirty parity violated for " + yubi::to_string(conv));
    }
}

void test_par_bond_invariant_on_coupon_date() {
    yubi::BondSpec bond{
        "PAR-BOND",
        yubi::Date::make(2025, 1, 1),
        yubi::Date::make(2030, 1, 1),
        100.0L,
        0.06L,
        2,
        yubi::DayCountConvention::THIRTY_360
    };
    auto res = yubi::price_bond(bond, yubi::Date::make(2026, 1, 1), 0.06L);
    require(std::fabs(res.accrued_interest) <= 1e-12L, "Accrued interest must be 0 on coupon date");
    require(std::fabs(res.clean_price - 100.0L) <= 1e-12L, "Par bond clean price must equal face value");
    require(std::fabs(res.dirty_price - 100.0L) <= 1e-12L, "Par bond dirty price must equal face value");
}

void test_monotonicity_and_positive_convexity() {
    yubi::BondSpec bond{
        "MONO-BOND",
        yubi::Date::make(2024, 6, 15),
        yubi::Date::make(2034, 6, 15),
        1000.0L,
        0.07L,
        2,
        yubi::DayCountConvention::ACT_365F
    };
    yubi::Date settle = yubi::Date::make(2026, 8, 20);
    const std::vector<long double> yields = {0.00L, 0.02L, 0.05L, 0.08L, 0.12L, 0.25L};

    std::vector<yubi::PricingResult> results;
    for (long double y : yields) {
        results.push_back(yubi::price_bond(bond, settle, y));
    }

    require(std::fabs(results[0].price_elasticity_of_demand) <= 1e-12L, "PED at ytm=0 must be 0");
    for (std::size_t i = 0; i + 1 < results.size(); ++i) {
        require(results[i].dirty_price > results[i + 1].dirty_price, "Dirty price must strictly decrease with YTM");
        require(results[i + 1].convexity > 0.0L, "Convexity must be strictly positive");
        require(results[i + 1].modified_duration > 0.0L, "Modified duration must be strictly positive");
        require(results[i + 1].price_elasticity_of_demand < 0.0L, "PED must be negative for ytm > 0");
    }
}

void test_taylor_duration_convexity_approximation() {
    yubi::BondSpec bond{
        "TAYLOR-BOND",
        yubi::Date::make(2024, 3, 15),
        yubi::Date::make(2034, 3, 15),
        1000.0L,
        0.065L,
        2,
        yubi::DayCountConvention::THIRTY_360
    };
    yubi::Date settle = yubi::Date::make(2026, 5, 10);
    long double y0 = 0.07L;
    long double dy = 0.0005L;  // 5 bps shock

    auto p0 = yubi::price_bond(bond, settle, y0);
    auto p_up = yubi::price_bond(bond, settle, y0 + dy);

    long double exact_dp = p_up.dirty_price - p0.dirty_price;
    long double taylor_dp = p0.dirty_price * (-p0.modified_duration * dy + 0.5L * p0.convexity * dy * dy);
    long double rel_err = std::fabs(exact_dp - taylor_dp) / p0.dirty_price;
    require(rel_err < 1e-8L, "2nd-order Taylor duration/convexity approximation error too large");
}

void test_ped_matches_finite_difference() {
    yubi::BondSpec bond{
        "PED-BOND",
        yubi::Date::make(2025, 1, 15),
        yubi::Date::make(2032, 1, 15),
        1000.0L,
        0.075L,
        4,
        yubi::DayCountConvention::ACT_365F
    };
    yubi::Date settle = yubi::Date::make(2026, 12, 6);
    long double y0 = 0.08L;
    long double dy = 1e-6L;

    auto p0 = yubi::price_bond(bond, settle, y0);
    auto p_up = yubi::price_bond(bond, settle, y0 + dy);
    auto p_dn = yubi::price_bond(bond, settle, y0 - dy);

    long double fd_ped = ((p_up.dirty_price - p_dn.dirty_price) / (2.0L * p0.dirty_price)) / (dy / y0);
    require(std::fabs(p0.price_elasticity_of_demand - fd_ped) < 1e-6L, "Analytical PED must match finite difference");
}

void test_day_count_boundaries_and_additivity() {
    long double yf_leap = yubi::year_fraction(
        yubi::Date::make(2024, 1, 1),
        yubi::Date::make(2025, 1, 1),
        yubi::DayCountConvention::ACT_ACT_ISDA
    );
    require(std::fabs(yf_leap - 1.0L) <= 1e-15L, "Full leap year ACT/ACT-ISDA must equal 1");

    // Multi-year additivity across leap and non-leap years
    yubi::Date a = yubi::Date::make(2023, 7, 19);
    yubi::Date b = yubi::Date::make(2024, 2, 29);
    yubi::Date c = yubi::Date::make(2026, 11, 3);
    for (auto conv : {yubi::DayCountConvention::ACT_360,
                      yubi::DayCountConvention::ACT_365F,
                      yubi::DayCountConvention::ACT_ACT_ISDA}) {
        long double ab = yubi::year_fraction(a, b, conv);
        long double bc = yubi::year_fraction(b, c, conv);
        long double ac = yubi::year_fraction(a, c, conv);
        require(std::fabs((ab + bc) - ac) <= 1e-14L, "Day-count additivity failed");
        require(std::fabs(yubi::year_fraction(b, a, conv) + ab) <= 1e-15L, "Day-count anti-symmetry failed");
    }

    // 30/360 US vs 30E/360 Eurobond divergence on Jan 15 -> Mar 31
    yubi::Date d_start = yubi::Date::make(2025, 1, 15);
    yubi::Date d_end = yubi::Date::make(2025, 3, 31);
    long double us30 = yubi::year_fraction(d_start, d_end, yubi::DayCountConvention::THIRTY_360);
    long double eu30 = yubi::year_fraction(d_start, d_end, yubi::DayCountConvention::THIRTY_E_360);
    require(std::fabs(us30 - (76.0L / 360.0L)) <= 1e-15L, "30/360 US should yield 76/360");
    require(std::fabs(eu30 - (75.0L / 360.0L)) <= 1e-15L, "30E/360 should yield 75/360");
}

void test_zero_coupon_and_stub_periods() {
    yubi::BondSpec zcb{
        "ZCB-2029",
        yubi::Date::make(2024, 1, 1),
        yubi::Date::make(2029, 1, 1),
        1000.0L,
        0.0L,
        2,
        yubi::DayCountConvention::ACT_365F
    };
    auto res_zcb = yubi::price_bond(zcb, yubi::Date::make(2026, 7, 2), 0.06L);
    require(std::fabs(res_zcb.accrued_interest) <= 1e-15L, "Zero-coupon bond accrued interest must be 0");
    require(std::fabs(res_zcb.clean_price - res_zcb.dirty_price) <= 1e-15L, "Zero-coupon clean == dirty");

    // Irregular short initial stub period (issued 2025-04-01, semi-annual maturing 2028-01-15)
    auto sched = yubi::generate_schedule(
        yubi::Date::make(2025, 4, 1),
        yubi::Date::make(2028, 1, 15),
        1000.0L,
        0.08L,
        2,
        yubi::DayCountConvention::ACT_365F
    );
    require(sched.size() == 6, "Stub schedule should have 6 periods");
    require(sched[0].accrual_start == yubi::Date::make(2025, 4, 1), "First stub starts at issue_date");
    require(sched[0].payment_date == yubi::Date::make(2025, 7, 15), "First stub pays on 2025-07-15");
    require(sched[0].coupon_amount < sched[1].coupon_amount, "Short stub coupon must be strictly less than regular coupon");
}

void test_adversarial_and_invalid_inputs() {
    yubi::BondSpec bond{
        "ERR-BOND",
        yubi::Date::make(2025, 1, 1),
        yubi::Date::make(2027, 1, 1),
        100.0L,
        0.05L,
        1,
        yubi::DayCountConvention::ACT_360
    };
    require_throws([&]() { yubi::price_bond(bond, yubi::Date::make(2024, 12, 31), 0.05L); }, "settlement < issue");
    require_throws([&]() { yubi::price_bond(bond, yubi::Date::make(2027, 1, 1), 0.05L); }, "settlement == maturity");
    require_throws([&]() { yubi::price_bond(bond, yubi::Date::make(2026, 1, 1), -1.0L); }, "1 + y/freq <= 0");

    yubi::BondSpec bad_freq = bond;
    bad_freq.frequency = 3;
    require_throws([&]() { yubi::price_bond(bad_freq, yubi::Date::make(2026, 1, 1), 0.05L); }, "invalid frequency");

    yubi::BondSpec bad_face = bond;
    bad_face.face_value = -100.0L;
    require_throws([&]() { yubi::price_bond(bad_face, yubi::Date::make(2026, 1, 1), 0.05L); }, "negative face value");
}

void test_randomized_stress_1000_bonds() {
    std::mt19937_64 rng(20261206ULL);
    const int32_t freqs[4] = {1, 2, 4, 12};
    const yubi::DayCountConvention convs[5] = {
        yubi::DayCountConvention::ACT_360,
        yubi::DayCountConvention::ACT_365F,
        yubi::DayCountConvention::THIRTY_360,
        yubi::DayCountConvention::THIRTY_E_360,
        yubi::DayCountConvention::ACT_ACT_ISDA
    };

    std::uniform_int_distribution<int> issue_year_dist(2020, 2025);
    std::uniform_int_distribution<int> month_dist(1, 12);
    std::uniform_int_distribution<int> day_dist(1, 28);
    std::uniform_int_distribution<int> tenor_dist(1, 20);
    std::uniform_int_distribution<int> freq_idx_dist(0, 3);
    std::uniform_int_distribution<int> conv_idx_dist(0, 4);
    std::uniform_real_distribution<double> coupon_dist(0.0, 0.14);
    std::uniform_real_distribution<double> ytm_dist(0.005, 0.18);
    std::uniform_real_distribution<double> face_dist(100.0, 100000.0);

    for (int i = 0; i < 1000; ++i) {
        int y0 = issue_year_dist(rng);
        int m0 = month_dist(rng);
        int d0 = day_dist(rng);
        int tenor = tenor_dist(rng);
        yubi::Date issue = yubi::Date::make(y0, m0, d0);
        yubi::Date mat = yubi::Date::make(y0 + tenor, m0, d0);

        int64_t total_days = yubi::Date::days_between(issue, mat);
        std::uniform_int_distribution<int64_t> settle_offset_dist(0, total_days - 1);
        int64_t offset = settle_offset_dist(rng);
        yubi::Date settle = issue;
        // Advance settle safely using month/day increments bounded before mat
        int32_t approx_months = static_cast<int32_t>(offset / 31);
        if (approx_months > 0) {
            settle = issue.add_months(approx_months);
        }
        if (settle >= mat) {
            settle = issue;
        }

        yubi::BondSpec bond{
            "FUZZ-" + std::to_string(i),
            issue,
            mat,
            static_cast<long double>(face_dist(rng)),
            static_cast<long double>(coupon_dist(rng)),
            freqs[freq_idx_dist(rng)],
            convs[conv_idx_dist(rng)]
        };

        long double ytm = static_cast<long double>(ytm_dist(rng));
        auto r1 = yubi::price_bond(bond, settle, ytm);
        auto r2 = yubi::price_bond(bond, settle, ytm + 0.01L);

        require(std::isfinite(static_cast<double>(r1.dirty_price)), "Dirty price must be finite");
        require(r1.dirty_price > 0.0L, "Dirty price must be positive");
        require(std::fabs(r1.dirty_price - (r1.clean_price + r1.accrued_interest)) <= 1e-9L,
                "Fuzz parity invariant failed");
        require(r1.dirty_price > r2.dirty_price, "Fuzz monotonicity failed");
        require(r1.convexity > 0.0L, "Fuzz positive convexity failed");
        require(r1.price_elasticity_of_demand < 0.0L, "Fuzz negative PED failed");
    }
}

}  // namespace

int main() {
    try {
        run_test("clean_dirty_accrued_parity", test_clean_dirty_accrued_parity);
        run_test("par_bond_invariant_on_coupon_date", test_par_bond_invariant_on_coupon_date);
        run_test("monotonicity_and_positive_convexity", test_monotonicity_and_positive_convexity);
        run_test("taylor_duration_convexity_approximation", test_taylor_duration_convexity_approximation);
        run_test("ped_matches_finite_difference", test_ped_matches_finite_difference);
        run_test("day_count_boundaries_and_additivity", test_day_count_boundaries_and_additivity);
        run_test("zero_coupon_and_stub_periods", test_zero_coupon_and_stub_periods);
        run_test("adversarial_and_invalid_inputs", test_adversarial_and_invalid_inputs);
        run_test("randomized_stress_1000_bonds", test_randomized_stress_1000_bonds);

        std::cout << "\nALL " << g_tests_run << " INVARIANT TEST SUITES PASSED.\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[FAIL] " << ex.what() << "\n";
        return 1;
    }
}
