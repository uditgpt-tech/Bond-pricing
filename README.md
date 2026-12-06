# Yubi Engineering Campus Challenge — Problem 1: High-Precision Bond Pricing Engine

Deterministic, zero-dependency C++14 fixed-income valuation engine implementing 80-bit extended-precision (`long double`) discounting with Neumaier compensated summation, ISDA/ICMA day-count conventions (`ACT/360`, `ACT/365F`, `30/360`, `30E/360`, `ACT/ACT-ISDA`), backward-rolled cash-flow schedule generation with stub-period handling, Modified Duration, Convexity, DV01, and Price Elasticity of Demand (PED).

## Repository Layout
```
yubi-challenge-1-bond-pricing/
├── README.md                 # Architectural flow and one-command execution
├── SUBMISSION.md             # Technical write-up (< 800 words, challenge template)
├── Dockerfile                # Pinned GCC 13.3.0 container build & run
├── Makefile                  # Reproducible C++14 -O3 build, test, and run targets
├── data/
│   └── sample_bonds.csv      # Dynamic market data input for batch valuation
├── src/
│   ├── date.hpp              # O(1) Howard Hinnant civil-date arithmetic & clamping
│   ├── day_count.hpp         # DayCountConvention enum & exact year_fraction API
│   ├── schedule.hpp          # Backward-rolled cash-flow schedule interface
│   ├── bond_engine.hpp       # BondSpec, PricingResult, price_bond API
│   ├── engine.cpp            # Core pricing, day-count, and schedule implementation
│   ├── server.hpp            # Zero-dependency HTTP/1.1 localhost server & JSON API
│   ├── web_ui.hpp            # Embedded HTML/SVG interactive Bond Pricing Workbench
│   └── main.cpp              # CSV evaluator, 200k benchmark, and --serve Web UI mode
└── tests/
    └── test_invariants.cpp   # 9 automated unit, edge-case, and 1,000-bond fuzz suites
```

## Architectural Execution Flow
1. **Calendar Layer (`src/date.hpp`)**: Branchless `O(1)` civil-to-serial day mapping (`days_between`), leap-year checks, and month-end clamped `add_months`.
2. **Day-Count Engine (`src/day_count.hpp`, `src/engine.cpp`)**: Exact year fractions for `ACT/360`, `ACT/365F`, `30/360` (US), `30E/360` (Eurobond), and `ACT/ACT-ISDA` across multi-year leap boundaries.
3. **Schedule Generator (`src/schedule.hpp`, `src/engine.cpp`)**: Backward roll from `maturity_date` to `issue_date` with end-of-month February adjustment and pro-rated irregular initial stub coupons.
4. **Pricing Core (`src/bond_engine.hpp`, `src/engine.cpp`)**: Computes Dirty Price, Accrued Interest, Clean Price, Macaulay/Modified Duration, Convexity, DV01, and PED using `std::exp(-t*f * std::log1p(y/f))` and Neumaier compensated summation.

## One-Command Execution

**Via Make (Linux / macOS / MinGW):**
```bash
make run
```

**Via Docker (Pinned Environment):**
```bash
docker build -t yubi-bond-engine . && docker run --rm yubi-bond-engine
```

**Direct Windows MinGW One-Liner (no `make` alias required):**
```powershell
g++ -std=c++14 -O3 -Wall -Wextra -Werror -pedantic -Isrc src/engine.cpp tests/test_invariants.cpp -o test_invariants.exe && .\test_invariants.exe && g++ -std=c++14 -O3 -Wall -Wextra -Werror -pedantic -Isrc src/engine.cpp src/main.cpp -lws2_32 -o bond_engine.exe && .\bond_engine.exe data\sample_bonds.csv
```

**Interactive Web Dashboard (Optional Local UI):**
```powershell
.\bond_engine.exe --serve 8080
# Open http://127.0.0.1:8080 in your browser
```
