#include "bond_engine.hpp"
#include "date.hpp"
#include "day_count.hpp"
#include "server.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

std::string trim(const std::string& s) {
    std::size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    std::size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

std::vector<yubi::MarketEntry> load_csv(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        throw std::runtime_error("Failed to open CSV file: " + path);
    }

    std::vector<yubi::MarketEntry> rows;
    std::string line;
    bool header_skipped = false;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (!header_skipped) {
            header_skipped = true;
            continue;
        }

        std::stringstream ss(line);
        std::string cell;
        std::vector<std::string> cols;
        while (std::getline(ss, cell, ',')) {
            cols.push_back(trim(cell));
        }
        if (cols.size() != 9) {
            throw std::runtime_error("Malformed CSV row (expected 9 columns): " + line);
        }

        yubi::BondSpec spec{
            cols[0],
            yubi::Date::parse_iso(cols[1]),
            yubi::Date::parse_iso(cols[2]),
            std::stold(cols[3]),
            std::stold(cols[4]),
            std::stoi(cols[5]),
            yubi::parse_convention(cols[6])
        };
        rows.push_back(yubi::MarketEntry{
            spec,
            yubi::Date::parse_iso(cols[7]),
            std::stold(cols[8])
        });
    }
    return rows;
}

std::vector<yubi::MarketEntry> default_portfolio() {
    return {
        {
            {"YUBI-CORP-2030", yubi::Date::make(2025, 1, 15), yubi::Date::make(2030, 1, 15),
             1000.0L, 0.0850L, 2, yubi::DayCountConvention::THIRTY_360},
            yubi::Date::make(2026, 12, 6), 0.0780L
        },
        {
            {"IN-GSEC-2032", yubi::Date::make(2024, 6, 1), yubi::Date::make(2032, 6, 1),
             100.0L, 0.0718L, 2, yubi::DayCountConvention::ACT_365F},
            yubi::Date::make(2026, 12, 6), 0.0780L
        },
        {
            {"US-UST-2029", yubi::Date::make(2024, 2, 29), yubi::Date::make(2029, 2, 28),
             100.0L, 0.0425L, 2, yubi::DayCountConvention::ACT_ACT_ISDA},
            yubi::Date::make(2026, 12, 6), 0.0780L
        }
    };
}

inline double monotonic_ns() {
#ifdef _WIN32
    static LARGE_INTEGER freq = []() {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f;
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return (static_cast<double>(counter.QuadPart) * 1e9) / static_cast<double>(freq.QuadPart);
#else
    auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<double>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
#endif
}

void run_benchmark(const std::vector<yubi::MarketEntry>& rows, std::size_t batches, std::size_t batch_size) {
    const std::size_t n = rows.size();
    const std::size_t total_evals = batches * batch_size;
    std::vector<double> per_bond_ns;
    per_bond_ns.reserve(batches);

    volatile long double sink = 0.0L;
    for (std::size_t i = 0; i < 2000; ++i) {
        const auto& r = rows[i % n];
        sink += yubi::price_bond(r.spec, r.settlement_date, r.ytm).dirty_price;
    }

    double total_start = monotonic_ns();
    for (std::size_t b = 0; b < batches; ++b) {
        double t0 = monotonic_ns();
        for (std::size_t j = 0; j < batch_size; ++j) {
            const auto& r = rows[(b * batch_size + j) % n];
            yubi::PricingResult res = yubi::price_bond(r.spec, r.settlement_date, r.ytm);
            sink += res.dirty_price;
        }
        double t1 = monotonic_ns();
        per_bond_ns.push_back((t1 - t0) / static_cast<double>(batch_size));
    }
    double total_end = monotonic_ns();
    (void)sink;

    std::sort(per_bond_ns.begin(), per_bond_ns.end());
    double total_ms = (total_end - total_start) / 1e6;
    double throughput = (static_cast<double>(total_evals) / total_ms) * 1000.0;
    double mean_ns = (total_end - total_start) / static_cast<double>(total_evals);

    auto pct = [&](double p) -> double {
        std::size_t idx = static_cast<std::size_t>(p * static_cast<double>(per_bond_ns.size() - 1));
        return per_bond_ns[idx];
    };

    std::cout << "\n=== Performance Benchmark (" << total_evals << " valuations; "
              << batches << " batches x " << batch_size << ") ===\n"
              << std::fixed << std::setprecision(2)
              << "Total Elapsed     : " << total_ms << " ms\n"
              << "Throughput        : " << std::setprecision(0) << throughput << " bonds/sec\n"
              << std::setprecision(1)
              << "Mean Latency/Bond : " << mean_ns << " ns\n"
              << "Batch-Amort p50   : " << pct(0.50) << " ns\n"
              << "Batch-Amort p95   : " << pct(0.95) << " ns\n"
              << "Batch-Amort p99   : " << pct(0.99) << " ns\n"
              << "Batch-Amort max   : " << per_bond_ns.back() << " ns\n";
}

}  // namespace

int main(int argc, char** argv) {
    try {
        bool serve_mode = false;
        uint16_t port = 8080;
        std::string csv_path;

        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--serve") {
                serve_mode = true;
                if (i + 1 < argc && argv[i + 1][0] != '-') {
                    port = static_cast<uint16_t>(std::stoi(argv[++i]));
                }
            } else {
                csv_path = arg;
            }
        }

        std::vector<yubi::MarketEntry> portfolio;
        if (!csv_path.empty()) {
            portfolio = load_csv(csv_path);
        } else {
            std::ifstream probe("data/sample_bonds.csv");
            if (probe.is_open()) {
                probe.close();
                portfolio = load_csv("data/sample_bonds.csv");
            } else {
                portfolio = default_portfolio();
            }
        }

        if (portfolio.empty()) {
            throw std::runtime_error("No bond rows to evaluate.");
        }

        if (serve_mode) {
            return yubi::run_http_server(port, portfolio, monotonic_ns);
        }

        std::cout << "=== Yubi High-Precision Bond Pricing Engine (C++14 / 80-bit Extended Decimal) ===\n";
        std::cout << std::fixed << std::setprecision(6);
        for (const auto& row : portfolio) {
            yubi::PricingResult res = yubi::price_bond(row.spec, row.settlement_date, row.ytm);
            std::cout << "[" << res.bond_id << "] "
                      << "Clean=" << static_cast<double>(res.clean_price)
                      << " | Accrued=" << static_cast<double>(res.accrued_interest)
                      << " | Dirty=" << static_cast<double>(res.dirty_price)
                      << " | ModDur=" << static_cast<double>(res.modified_duration)
                      << " | Conv=" << static_cast<double>(res.convexity)
                      << " | DV01=" << static_cast<double>(res.dv01)
                      << " | PED=" << static_cast<double>(res.price_elasticity_of_demand)
                      << "\n";
        }

        run_benchmark(portfolio, 200, 1000);
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Error: " << ex.what() << "\n";
        return 1;
    }
}
