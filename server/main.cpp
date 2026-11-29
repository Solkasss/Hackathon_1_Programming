/*
/  QueueDesk HTTP server (cpp-httplib). Data lives only in memory. The UI is served at "/".
/
/  Local development (default): listens on 127.0.0.1, accepts only localhost Host headers,
/  no password unless QUEUEDESK_PASSWORD is set.
/      queuedesk_web [port] [frontend dir]          defaults: 8080, <repo>/frontend
/
/  Deployment mode (enabled when PORT is set, e.g. on Render, or QUEUEDESK_MODE=deploy):
/  listens on 0.0.0.0:$PORT and requires HTTP Basic authentication.
/      PORT                     port to listen on (set by Render)
/      QUEUEDESK_PASSWORD       required in deployment mode
/      QUEUEDESK_USER           login name (default "admin")
/      QUEUEDESK_ALLOWED_HOSTS  extra allowed Host names, comma-separated (e.g. a custom domain)
/      RENDER_EXTERNAL_HOSTNAME allowed automatically (set by Render)
/      QUEUEDESK_HOST           bind address override
/      QUEUEDESK_FRONTEND_DIR   frontend directory override
/  GET /healthz answers without authentication and exposes no data.
*/

#include <csignal>
#include <cstdlib>
#include <iostream>

#include "httplib.h"
#include "DeskApi.h"
#include "Input.h"
#include "Json.h"

#ifndef QUEUEDESK_FRONTEND_DIR
#define QUEUEDESK_FRONTEND_DIR "frontend"
#endif

namespace {

httplib::Server* g_server = nullptr;

void onSignal(int) {
    if (g_server != nullptr) g_server->stop();
}

struct Config {
    bool deploy = false;
    std::string bindHost = "127.0.0.1";
    int port = 8080;
    std::string frontendDir = QUEUEDESK_FRONTEND_DIR;
    std::string allowedHosts;   // ",name1,name2," in lower case
    std::string expectedAuth;   // full "Basic ..." header value; empty = no authentication
};

std::string env(const char* key) {
    const char* value = std::getenv(key);
    return value != nullptr ? value : "";
}

std::string lower(std::string s) {
    for (std::string::size_type i = 0; i < s.size(); ++i) {
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] - 'A' + 'a');
    }
    return s;
}

// Adds comma-separated names to the ",a,b," list.
void addHosts(std::string& list, const std::string& names) {
    std::string::size_type start = 0;
    while (start <= names.size()) {
        std::string::size_type end = names.find(',', start);
        if (end == std::string::npos) end = names.size();
        const std::string name = lower(trimSpaces(names.substr(start, end - start)));
        if (!name.empty()) {
            if (list.empty()) list = ",";
            list += name + ",";
        }
        start = end + 1;
    }
}

// Host header without the port: "name:port" -> "name", "[::1]:8080" -> "[::1]".
std::string hostName(const std::string& host) {
    if (!host.empty() && host[0] == '[') return lower(host.substr(0, host.find(']') + 1));
    return lower(host.substr(0, host.find(':')));
}

bool isLocalName(const std::string& name) {
    return name == "127.0.0.1" || name == "localhost" || name == "[::1]";
}

bool hostAllowed(const Config& cfg, const std::string& host) {
    const std::string name = hostName(host);
    if (name.empty()) return false;
    if (!cfg.allowedHosts.empty() && cfg.allowedHosts.find("," + name + ",") != std::string::npos) return true;
    if (!cfg.deploy) return isLocalName(name);
    return cfg.allowedHosts.empty();   // deployment without a configured host list: any Host (warned at startup)
}

// Writes from a browser must come from this same site: Origin (if sent) must equal
// scheme://<Host>, and cross-site fetches are rejected. Protects Basic auth against CSRF.
bool sameOrigin(const httplib::Request& req) {
    const std::string site = req.get_header_value("Sec-Fetch-Site");
    if (site == "cross-site" || site == "same-site") return false;
    if (!req.has_header("Origin")) return true;   // non-browser clients
    const std::string origin = lower(req.get_header_value("Origin"));
    const std::string host = lower(req.get_header_value("Host"));
    return !host.empty() && (origin == "http://" + host || origin == "https://" + host);
}

// Standard base64 (unsigned arithmetic; httplib's encoder shifts a signed int).
std::string base64(const std::string& in) {
    static const char* ABC = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    std::string::size_type i = 0;
    for (; i + 2 < in.size(); i += 3) {
        const unsigned v = (static_cast<unsigned char>(in[i]) << 16) |
                           (static_cast<unsigned char>(in[i + 1]) << 8) |
                           static_cast<unsigned char>(in[i + 2]);
        out += ABC[(v >> 18) & 63]; out += ABC[(v >> 12) & 63]; out += ABC[(v >> 6) & 63]; out += ABC[v & 63];
    }
    if (i < in.size()) {
        unsigned v = static_cast<unsigned>(static_cast<unsigned char>(in[i])) << 16;
        if (i + 1 < in.size()) v |= static_cast<unsigned>(static_cast<unsigned char>(in[i + 1])) << 8;
        out += ABC[(v >> 18) & 63];
        out += ABC[(v >> 12) & 63];
        out += i + 1 < in.size() ? ABC[(v >> 6) & 63] : '=';
        out += '=';
    }
    return out;
}

// Comparison whose time does not depend on where the strings differ.
bool safeEqual(const std::string& a, const std::string& b) {
    const std::string::size_type n = a.size() > b.size() ? a.size() : b.size();
    unsigned diff = a.size() == b.size() ? 0u : 1u;
    for (std::string::size_type i = 0; i < n; ++i) {
        const unsigned char x = i < a.size() ? static_cast<unsigned char>(a[i]) : 0;
        const unsigned char y = i < b.size() ? static_cast<unsigned char>(b[i]) : 0;
        diff |= static_cast<unsigned>(x ^ y);
    }
    return diff == 0;
}

void jsonError(httplib::Response& res, int status, const char* code, const char* message) {
    std::string body = "{\"ok\":false,\"code\":";
    jsonString(body, code);
    body += ",\"message\":";
    jsonString(body, message);
    body += '}';
    res.status = status;
    res.set_content(body, "application/json; charset=utf-8");
}

// Returns false (after printing why) if the configuration is unusable.
bool loadConfig(int argc, char** argv, Config& cfg) {
    const std::string envPort = env("PORT");
    cfg.deploy = !envPort.empty() || env("QUEUEDESK_MODE") == "deploy";

    if (argc > 1) {
        if (!parseInt(argv[1], cfg.port) || cfg.port < 1 || cfg.port > 65535) {
            std::cerr << "Usage: queuedesk_web [port 1-65535] [frontend dir]\n";
            return false;
        }
    } else if (!envPort.empty() && (!parseInt(envPort, cfg.port) || cfg.port < 1 || cfg.port > 65535)) {
        std::cerr << "PORT must be a number from 1 to 65535.\n";
        return false;
    }

    const std::string bind = env("QUEUEDESK_HOST");
    cfg.bindHost = !bind.empty() ? bind : (cfg.deploy ? "0.0.0.0" : "127.0.0.1");

    const std::string dir = env("QUEUEDESK_FRONTEND_DIR");
    if (argc > 2) cfg.frontendDir = argv[2];
    else if (!dir.empty()) cfg.frontendDir = dir;

    addHosts(cfg.allowedHosts, env("RENDER_EXTERNAL_HOSTNAME"));
    addHosts(cfg.allowedHosts, env("QUEUEDESK_ALLOWED_HOSTS"));

    const std::string password = env("QUEUEDESK_PASSWORD");
    if (cfg.deploy && password.empty()) {
        std::cerr << "QUEUEDESK_PASSWORD must be set in deployment mode.\n";
        return false;
    }
    if (!password.empty()) {
        std::string user = env("QUEUEDESK_USER");
        if (user.empty()) user = "admin";
        if (user.find(':') != std::string::npos) {
            std::cerr << "QUEUEDESK_USER must not contain ':'.\n";
            return false;
        }
        cfg.expectedAuth = "Basic " + base64(user + ":" + password);
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    Config cfg;
    if (!loadConfig(argc, argv, cfg)) return 1;

    DeskApi api;
    httplib::Server svr;

    // Request checks, in order: health check, Host (DNS rebinding), password, same-origin
    // writes (CSRF), JSON content type on POST (forces a CORS preflight this server never grants).
    svr.set_pre_routing_handler([&cfg](const httplib::Request& req, httplib::Response& res) {
        using HR = httplib::Server::HandlerResponse;
        if (req.path == "/healthz") return HR::Unhandled;

        if (!hostAllowed(cfg, req.get_header_value("Host"))) {
            jsonError(res, 403, "ForbiddenHost", "This host name is not allowed.");
            return HR::Handled;
        }
        if (!cfg.expectedAuth.empty() && !safeEqual(req.get_header_value("Authorization"), cfg.expectedAuth)) {
            res.set_header("WWW-Authenticate", "Basic realm=\"QueueDesk\", charset=\"UTF-8\"");
            jsonError(res, 401, "Unauthorized", "Authentication required.");
            return HR::Handled;
        }
        if (req.method != "GET" && req.method != "HEAD" && !sameOrigin(req)) {
            jsonError(res, 403, "ForbiddenOrigin", "Cross-site requests are not allowed.");
            return HR::Handled;
        }
        if (req.method == "POST" &&
            req.get_header_value("Content-Type").rfind("application/json", 0) != 0) {
            jsonError(res, 415, "UnsupportedMediaType", "POST requests need Content-Type: application/json.");
            return HR::Handled;
        }
        return HR::Unhandled;
    });

    svr.Get("/healthz", [](const httplib::Request&, httplib::Response& res) {
        res.set_content("{\"ok\":true}", "application/json; charset=utf-8");
    });

    registerRoutes(svr, api);

    // Static frontend on the same origin as the API. httplib tries files first for GET,
    // then falls through to the /api routes (frontend/ has no api/ subdirectory).
    if (!svr.set_mount_point("/", cfg.frontendDir)) {
        std::cerr << "Warning: frontend directory not found: " << cfg.frontendDir << " (API only)\n";
    }

    svr.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (res.body.empty()) {
            jsonError(res, res.status, "HttpError", res.status == 404 ? "Unknown endpoint." : "Request failed.");
        }
    });
    svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr) {
        jsonError(res, 500, "InternalError", "Internal server error.");
    });
    // Security headers on every response (including errors and static files).
    svr.set_post_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("X-Frame-Options", "DENY");
        res.set_header("Referrer-Policy", "no-referrer");
        res.set_header("Cache-Control", "no-store");
    });
    svr.set_payload_max_length(16 * 1024);

    g_server = &svr;
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    if (cfg.deploy && cfg.allowedHosts.empty()) {
        std::cerr << "Warning: no RENDER_EXTERNAL_HOSTNAME or QUEUEDESK_ALLOWED_HOSTS set; any Host header is accepted.\n";
    }
    std::cout << "QueueDesk on http://" << cfg.bindHost << ":" << cfg.port << "/  (API under /api"
              << (cfg.deploy ? ", deployment mode" : "")
              << (cfg.expectedAuth.empty() ? ", no password" : ", password required") << ")\n" << std::flush;
    if (!svr.listen(cfg.bindHost, cfg.port)) {
        std::cerr << "Cannot listen on " << cfg.bindHost << ":" << cfg.port << "\n";
        destroyDesk(api.desk);
        return 1;
    }

    destroyDesk(api.desk);   // free all nodes on shutdown
    std::cout << "Stopped.\n";
    return 0;
}
