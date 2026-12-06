#ifndef YUBI_SERVER_HPP
#define YUBI_SERVER_HPP

#include "bond_engine.hpp"
#include "date.hpp"
#include "day_count.hpp"
#include "web_ui.hpp"

#include <cctype>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace yubi {

struct MarketEntry {
    BondSpec spec;
    Date settlement_date;
    long double ytm;
};

namespace detail {

#ifdef _WIN32
using SocketHandle = SOCKET;
const SocketHandle kInvalidSocket = INVALID_SOCKET;
inline void close_socket(SocketHandle s) { closesocket(s); }
#else
using SocketHandle = int;
const SocketHandle kInvalidSocket = -1;
inline void close_socket(SocketHandle s) { close(s); }
#endif

inline std::string url_decode(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '+') {
            out.push_back(' ');
        } else if (in[i] == '%' && i + 2 < in.size()
                   && std::isxdigit(static_cast<unsigned char>(in[i + 1]))
                   && std::isxdigit(static_cast<unsigned char>(in[i + 2]))) {
            int val = std::stoi(in.substr(i + 1, 2), nullptr, 16);
            out.push_back(static_cast<char>(val));
            i += 2;
        } else {
            out.push_back(in[i]);
        }
    }
    return out;
}

inline std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        out.push_back(c);
    }
    return out;
}

inline std::map<std::string, std::string> parse_query(const std::string& q) {
    std::map<std::string, std::string> params;
    std::stringstream ss(q);
    std::string pair;
    while (std::getline(ss, pair, '&')) {
        std::size_t eq = pair.find('=');
        if (eq != std::string::npos) {
            params[url_decode(pair.substr(0, eq))] = url_decode(pair.substr(eq + 1));
        }
    }
    return params;
}

inline void send_all(SocketHandle sock, const char* data, std::size_t len) {
    std::size_t sent = 0;
    while (sent < len) {
#ifdef _WIN32
        int n = send(sock, data + sent, static_cast<int>(len - sent), 0);
#else
        ssize_t n = send(sock, data + sent, len - sent, 0);
#endif
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
    }
}

inline void send_response(SocketHandle sock, int status, const std::string& status_text,
                          const std::string& content_type, const std::string& body) {
    std::ostringstream hdr;
    hdr << "HTTP/1.1 " << status << " " << status_text << "\r\n"
        << "Content-Type: " << content_type << "\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n"
        << "Cache-Control: no-store\r\n\r\n";
    std::string h = hdr.str();
    send_all(sock, h.data(), h.size());
    send_all(sock, body.data(), body.size());
}

inline void parse_bond_request(const std::map<std::string, std::string>& q,
                               BondSpec& spec, Date& settle, long double& ytm) {
    auto get = [&](const std::string& k) -> std::string {
        auto it = q.find(k);
        if (it == q.end() || it->second.empty()) {
            throw std::invalid_argument("Missing query parameter: " + k);
        }
        return it->second;
    };
    spec = BondSpec{
        get("bond_id"),
        Date::parse_iso(get("issue")),
        Date::parse_iso(get("maturity")),
        std::stold(get("face")),
        std::stold(get("coupon")),
        std::stoi(get("freq")),
        parse_convention(get("conv"))
    };
    settle = Date::parse_iso(get("settle"));
    ytm = std::stold(get("ytm"));
}

}  // namespace detail

template <typename ClockFn>
inline int run_http_server(uint16_t port, const std::vector<MarketEntry>& sample_rows, ClockFn now_ns) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        std::cerr << "WSAStartup failed.\n";
        return 1;
    }
#endif

    detail::SocketHandle server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock == detail::kInvalidSocket) {
        std::cerr << "Failed to create socket.\n";
        return 1;
    }

    int opt = 1;
#ifdef _WIN32
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
#else
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);

    if (bind(server_sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        std::cerr << "Failed to bind 127.0.0.1:" << port << "\n";
        detail::close_socket(server_sock);
        return 1;
    }
    if (listen(server_sock, 16) != 0) {
        std::cerr << "listen() failed.\n";
        detail::close_socket(server_sock);
        return 1;
    }

    std::cout << "Yubi Bond Pricing UI running at http://127.0.0.1:" << port
              << " (Press Ctrl+C to stop)\n" << std::flush;

    while (true) {
        detail::SocketHandle client = accept(server_sock, nullptr, nullptr);
        if (client == detail::kInvalidSocket) continue;

        char buf[8192];
        int n = recv(client, buf, sizeof(buf) - 1, 0);
        if (n <= 0) {
            detail::close_socket(client);
            continue;
        }
        buf[n] = '\0';

        std::istringstream req(buf);
        std::string method, target;
        req >> method >> target;

        std::string path = target;
        std::string query_str;
        std::size_t qpos = target.find('?');
        if (qpos != std::string::npos) {
            path = target.substr(0, qpos);
            query_str = target.substr(qpos + 1);
        }

        if (path == "/" || path == "/index.html") {
            std::size_t chunk_count = 0;
            const char* const* chunks = get_web_ui_chunks(chunk_count);
            std::size_t total_len = 0;
            for (std::size_t i = 0; i < chunk_count; ++i) {
                total_len += std::strlen(chunks[i]);
            }
            std::ostringstream hdr;
            hdr << "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n"
                << "Content-Length: " << total_len << "\r\nConnection: close\r\n\r\n";
            std::string h = hdr.str();
            detail::send_all(client, h.data(), h.size());
            for (std::size_t i = 0; i < chunk_count; ++i) {
                detail::send_all(client, chunks[i], std::strlen(chunks[i]));
            }
        } else if (path == "/api/price") {
            try {
                BondSpec spec;
                Date settle{2026, 12, 6};
                long double ytm = 0.0L;
                detail::parse_bond_request(detail::parse_query(query_str), spec, settle, ytm);
                double t0 = now_ns();
                PricingResult res = price_bond(spec, settle, ytm);
                double t1 = now_ns();
                std::ostringstream js;
                js << std::fixed << std::setprecision(8)
                   << "{\"bond_id\":\"" << detail::json_escape(res.bond_id) << "\","
                   << "\"clean_price\":" << static_cast<double>(res.clean_price) << ","
                   << "\"accrued_interest\":" << static_cast<double>(res.accrued_interest) << ","
                   << "\"dirty_price\":" << static_cast<double>(res.dirty_price) << ","
                   << "\"modified_duration\":" << static_cast<double>(res.modified_duration) << ","
                   << "\"convexity\":" << static_cast<double>(res.convexity) << ","
                   << "\"dv01\":" << static_cast<double>(res.dv01) << ","
                   << "\"ped\":" << static_cast<double>(res.price_elasticity_of_demand) << ","
                   << "\"compute_ns\":" << (t1 - t0) << "}";
                detail::send_response(client, 200, "OK", "application/json", js.str());
            } catch (const std::exception& ex) {
                std::string err = std::string("{\"error\":\"") + detail::json_escape(ex.what()) + "\"}";
                detail::send_response(client, 400, "Bad Request", "application/json", err);
            }
        } else if (path == "/api/curve") {
            try {
                BondSpec spec;
                Date settle{2026, 12, 6};
                long double ytm = 0.0L;
                detail::parse_bond_request(detail::parse_query(query_str), spec, settle, ytm);
                std::ostringstream js;
                js << std::fixed << std::setprecision(6) << "{\"points\":[";
                for (int i = 0; i <= 20; ++i) {
                    long double y = static_cast<long double>(i) * 0.01L;
                    PricingResult res = price_bond(spec, settle, y);
                    if (i > 0) js << ",";
                    js << "{\"ytm\":" << static_cast<double>(y)
                       << ",\"dirty\":" << static_cast<double>(res.dirty_price) << "}";
                }
                js << "]}";
                detail::send_response(client, 200, "OK", "application/json", js.str());
            } catch (const std::exception& ex) {
                std::string err = std::string("{\"error\":\"") + detail::json_escape(ex.what()) + "\"}";
                detail::send_response(client, 400, "Bad Request", "application/json", err);
            }
        } else if (path == "/api/sample") {
            std::ostringstream js;
            js << std::fixed << std::setprecision(6) << "{\"rows\":[";
            for (std::size_t i = 0; i < sample_rows.size(); ++i) {
                const auto& r = sample_rows[i];
                PricingResult res = price_bond(r.spec, r.settlement_date, r.ytm);
                if (i > 0) js << ",";
                js << "{\"bond_id\":\"" << detail::json_escape(res.bond_id) << "\","
                   << "\"convention\":\"" << to_string(r.spec.convention) << "\","
                   << "\"clean_price\":" << static_cast<double>(res.clean_price) << ","
                   << "\"accrued_interest\":" << static_cast<double>(res.accrued_interest) << ","
                   << "\"dirty_price\":" << static_cast<double>(res.dirty_price) << ","
                   << "\"modified_duration\":" << static_cast<double>(res.modified_duration) << ","
                   << "\"convexity\":" << static_cast<double>(res.convexity) << ","
                   << "\"dv01\":" << static_cast<double>(res.dv01) << ","
                   << "\"ped\":" << static_cast<double>(res.price_elasticity_of_demand) << "}";
            }
            js << "]}";
            detail::send_response(client, 200, "OK", "application/json", js.str());
        } else {
            detail::send_response(client, 404, "Not Found", "text/plain", "Not Found");
        }
        detail::close_socket(client);
    }

    detail::close_socket(server_sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}

}  // namespace yubi

#endif  // YUBI_SERVER_HPP
