Submission Header: Problem 1 – High-Precision Bond Pricing Engine
Candidate Name: Udit Gupta
Institution & Roll Identifier: VIT Bhopal | 23BCE11527
GitHub Repository Link: https://github.com/uditgpt-tech/Bond-pricing
Target Commit Hash: 8415dc0573967a985b377781e1aeaa296fb3d350

## 1. Problem Definition
Fixed-income valuation requires deterministic, audit-grade computation of Dirty Price, Accrued Interest, Clean Price, Modified Duration, Convexity, DV01, and Price Elasticity of Demand (PED) across heterogeneous day-count conventions (`ACT/360`, `ACT/365F`, `30/360`, `30E/360`, `ACT/ACT-ISDA`), payment frequencies (`1, 2, 4, 12`), and irregular calendar boundaries (leap years, month-end clamping, stub periods) at sub-microsecond latency.

## 2. Solution Approach with Usecase
- **User Workflow**: Analysts or upstream risk pipelines supply bond term sheets and market yields via `data/sample_bonds.csv` (or C++ API `yubi::price_bond`). The engine parses ISO dates, generates backward-rolled cash-flow schedules, discounts future flows, and outputs prices and sensitivities.
- **Decision Trade-Off & Rationale**: Selected zero-dependency ISO C++14 with 80-bit extended-precision `long double` (~19 decimal digits) and Neumaier compensated summation instead of arbitrary-precision heap-allocated `BigDecimal` libraries. This avoids dynamic allocation per arithmetic operation while maintaining `< 1e-12` pricing parity and >700k valuations/sec throughput.

## 3. User Interface Design
Provides both a headless deterministic CLI (`bond_engine <csv_path>`) for automated benchmarking and an optional embedded HTTP/1.1 workbench (`bond_engine --serve 8080`, `src/server.hpp`, `src/web_ui.hpp`) with live term-sheet inputs, YTM slider, SVG price-yield convexity curve, and portfolio table.

## 4. System Architecture & Technical Approach
- **Calendar Arithmetic (`src/date.hpp`)**: Uses Howard Hinnant's branchless integer civil-to-serial-day formula (`O(1)` date differences without timezone/DST state) and month-end clamping (`add_months`).
- **Day-Count & Schedule (`src/engine.cpp`)**: Implements `ACT/360`, `ACT/365F`, `30/360` US, `30E/360`, and multi-year leap-split `ACT/ACT-ISDA`. Schedules roll backward from `maturity_date` to `issue_date`, pro-rating irregular initial stub periods while preserving regular end-of-month February schedules.
- **Discounting & Sensitivities**: Evaluates discount factors via `exp(-t*f * log1p(y/f))` for numerical stability near zero yield, accumulating Dirty Price, Macaulay/Modified Duration, and discrete-compounded Convexity with Neumaier summation (`O(N)` in coupon count, single contiguous `std::vector<CashFlow>`).

## 5. Invariants, Concurrency & Edge Conditions
The engine is pure, stateless, and thread-safe (`const BondSpec&` input, no mutable globals). Nine automated test suites (`tests/test_invariants.cpp`) verify:
1. Clean + Accrued = Dirty parity (`<= 1e-12`) across all 5 conventions.
2. Par-bond convergence (`Clean == Face`, `Accrued == 0` when `YTM == Coupon` on coupon dates).
3. Strict price monotonicity in YTM and strictly positive Convexity.
4. 2nd-order Duration/Convexity Taylor error `< 1e-8 * P`.
5. Analytical PED (`-ModDur * ytm`) matches central finite differences (`< 1e-6`).
6. Leap-year `ACT/ACT-ISDA` additivity and `30/360` vs `30E/360` month-end divergence.
7. Zero-coupon bonds and short initial stub coupons.
8. Rejection of invalid settlements, negative face/coupons, bad frequencies, and `1 + y/f <= 0`.
9. 1,000-bond seeded fuzz stress test across all conventions and maturities up to 20 years.

## 6. Empirical Benchmarks & Performance Metrics
- **Environment**: Windows x64 host, `g++ (MinGW.org GCC-6.3.0-1) -std=c++14 -O3`, single-threaded execution on the 6-bond mixed portfolio in `data/sample_bonds.csv` (2,000 warmup + 200,000 measured valuations across 200 batches of 1,000, using `QueryPerformanceCounter` and a `volatile` sink to prevent dead-code elimination).
- **Measured Results**:
  - Total Elapsed: `275.23 ms`
  - Throughput: `726,666 bonds/sec`
  - Mean Latency: `1,376.1 ns/bond`
  - Batch-Amortized Latency: `p50 = 1,376.2 ns`, `p95 = 1,585.7 ns`, `p99 = 1,685.4 ns`, `max = 2,139.7 ns`

## 7. Trade-Off Analysis & Scalability Limits
- **Trade-Offs**: `std::vector<CashFlow>` allocates one small heap buffer per `price_bond` call to keep the API stateless and simple, trading ~150 ns of allocator overhead for zero shared state; `long double` trades arbitrary-digit software math for native x87 FPU execution.
- **10x Scale Bottlenecks & Remediation**: At 10x portfolio size (e.g., 10M+ live repricings across yield curves), per-call schedule `std::vector` allocation and single-threaded execution become primary bottlenecks. Remediation: pre-compute/cache `CashFlow` schedules per `BondSpec`, reuse a caller-owned scratch buffer, and shard pricing across worker threads (`std::thread` / OpenMP) since valuations are embarrassingly parallel.

## 8. AI Assistance Audit Log (Mandatory)
- **Tools Used**: Antigravity AI coding assistant (Gemini 4 Hydrogen).
- **Diagnosed Flaw & Fix**: During initial verification, the AI-generated test case for `30/360` US vs `30E/360` Eurobond divergence selected `2025-01-30` to `2025-03-31` expecting `61/360` vs `60/360`. Under `30/360` US rules, `d2` only stays `31` when `d1 < 30`; when `d1 == 30`, `d2` clamps to `30`, yielding `60/360` identically to `30E/360`. Additionally, the initial benchmark used MinGW `std::chrono::steady_clock`, whose 15.6 ms Windows tick produced `0.0 ns` p50 readings. Diagnosed both issues, replaced the test start date with `2025-01-15` (`76/360` vs `75/360`), and added `QueryPerformanceCounter` timing on Windows.
