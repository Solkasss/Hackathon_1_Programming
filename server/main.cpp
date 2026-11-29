/*
/  QueueDesk local HTTP API (cpp-httplib). Data lives only in memory.
/  Listens on 127.0.0.1 only. Usage: queuedesk_web [port] [frontend dir]
/  Defaults: port 8080, frontend dir = <repo>/frontend (set by CMake). The UI is served at "/".
*/

#include <csignal>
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

void jsonError(httplib::Response& res, int status, const char* code, const char* message) {
    std::string body = "{\"ok\":false,\"code\":";
    jsonString(body, code);
    body += ",\"message\":";
    jsonString(body, message);
    body += '}';
    res.status = status;
    res.set_content(body, "application/json; charset=utf-8");
}

bool isLocalHost(const std::string& host) {
    // Host is "name" or "name:port"; an IPv6 literal is "[addr]" or "[addr]:port".
    std::string name;
    if (!host.empty() && host[0] == '[') {
        name = host.substr(0, host.find(']') + 1);
    } else {
        name = host.substr(0, host.find(':'));
    }
    return name == "127.0.0.1" || name == "localhost" || name == "[::1]";
}

}  // namespace

int main(int argc, char** argv) {
    int port = 8080;
    if (argc > 1 && (!parseInt(argv[1], port) || port < 1 || port > 65535)) {
        std::cerr << "Usage: queuedesk_web [port 1-65535] [frontend dir]\n";
        return 1;
    }
    const std::string frontendDir = argc > 2 ? argv[2] : QUEUEDESK_FRONTEND_DIR;

    DeskApi api;
    httplib::Server svr;

    // Basic protection for a localhost API: reject foreign Host headers (DNS rebinding)
    // and require a JSON content type on writes so browsers cannot send them cross-origin
    // without a CORS preflight (which this server does not grant).
    svr.set_pre_routing_handler([](const httplib::Request& req, httplib::Response& res) {
        if (!isLocalHost(req.get_header_value("Host"))) {
            jsonError(res, 403, "ForbiddenHost", "Only localhost requests are accepted.");
            return httplib::Server::HandlerResponse::Handled;
        }
        if (req.method == "POST" &&
            req.get_header_value("Content-Type").rfind("application/json", 0) != 0) {
            jsonError(res, 415, "UnsupportedMediaType", "POST requests need Content-Type: application/json.");
            return httplib::Server::HandlerResponse::Handled;
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    registerRoutes(svr, api);

    // Static frontend on the same origin as the API. httplib tries files first for GET,
    // then falls through to the /api routes (frontend/ has no api/ subdirectory).
    if (!svr.set_mount_point("/", frontendDir)) {
        std::cerr << "Warning: frontend directory not found: " << frontendDir << " (API only)\n";
    }

    svr.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (res.body.empty()) {
            jsonError(res, res.status, "HttpError", res.status == 404 ? "Unknown endpoint." : "Request failed.");
        }
    });
    svr.set_exception_handler([](const httplib::Request&, httplib::Response& res, std::exception_ptr) {
        jsonError(res, 500, "InternalError", "Internal server error.");
    });
    svr.set_payload_max_length(16 * 1024);

    g_server = &svr;
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    std::cout << "QueueDesk on http://127.0.0.1:" << port << "/  (API under /api)\n" << std::flush;
    if (!svr.listen("127.0.0.1", port)) {
        std::cerr << "Cannot listen on 127.0.0.1:" << port << "\n";
        destroyDesk(api.desk);
        return 1;
    }

    destroyDesk(api.desk);   // free all nodes on shutdown
    std::cout << "Stopped.\n";
    return 0;
}
