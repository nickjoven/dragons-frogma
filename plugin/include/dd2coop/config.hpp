// Runtime session config, read from the Plane-A manifest at startup.
// Minimal hand-rolled key=value parser (ignores [sections]/comments/quotes) so we
// pull no TOML dependency into the plugin. Mirrors manifest/dd2coop.example.toml.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

namespace dd2coop {

struct Config {
    std::string role      = "host";        // "host" (authoritative) | "client"
    std::string bind_addr = "0.0.0.0";
    std::string peer_addr = "";            // the other PC's LAN IP
    uint16_t    port      = 27800;
    int         tick_hz   = 30;
    uint32_t    game_build = 0;            // [game].build_id, for the Hello gate

    bool is_host() const { return role == "host"; }
};

namespace detail {
inline std::string trim(std::string s) {
    auto issp = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    size_t b = 0, e = s.size();
    while (b < e && issp(s[b])) ++b;
    while (e > b && issp(s[e - 1])) --e;
    s = s.substr(b, e - b);
    if (s.size() >= 2 && (s.front() == '"' || s.front() == '\'') && s.back() == s.front())
        s = s.substr(1, s.size() - 2);
    return s;
}
} // namespace detail

// Best-effort load. Missing file / keys -> defaults left in place. Returns false
// only if the file could not be opened (caller may warn and fall back).
inline bool load_config(const char* path, Config& cfg) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        if (auto h = line.find('#'); h != std::string::npos) line = line.substr(0, h);
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;            // skips [sections] too
        std::string key = detail::trim(line.substr(0, eq));
        std::string val = detail::trim(line.substr(eq + 1));
        if (key.empty() || val.empty()) continue;

        if (key == "role")            cfg.role = val;
        else if (key == "bind_addr")  cfg.bind_addr = val;
        else if (key == "peer_addr")  cfg.peer_addr = val;
        else if (key == "port")       cfg.port = static_cast<uint16_t>(std::strtoul(val.c_str(), nullptr, 10));
        else if (key == "tick_hz")    cfg.tick_hz = std::atoi(val.c_str());
        else if (key == "build_id")   cfg.game_build = static_cast<uint32_t>(std::strtoul(val.c_str(), nullptr, 10));
    }
    return true;
}

} // namespace dd2coop
