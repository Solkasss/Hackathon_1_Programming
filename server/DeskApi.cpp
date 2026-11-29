#include "DeskApi.h"

#include <sstream>

#include "httplib.h"
#include "Input.h"
#include "Json.h"
#include "Messages.h"
#include "Operations.h"
#include "CallForecast.h"
#include "FindById.h"
#include "TypeStats.h"
#include "WaitTime.h"

namespace {

using httplib::Request;
using httplib::Response;

// ---------- Serialization of the core state ----------

void appendQueue(std::string& out, const LinkedQueue& q) {
    out += '[';
    for (const QNode* n = q.head; n != nullptr; n = n->next) {
        if (n != q.head) out += ',';
        jsonVisitor(out, n->data);
    }
    out += ']';
}

void appendServed(std::string& out, const Stack& s) {   // top of the stack first
    out += '[';
    for (const SNode* n = s.top; n != nullptr; n = n->next) {
        if (n != s.top) out += ',';
        jsonVisitor(out, n->data);
    }
    out += ']';
}

void appendStats(std::string& out, const DeskState& d) {   // F08
    int served = 0;
    int waiting = 0;
    double avg = 0.0;
    const Result r = getStats(d, served, waiting, avg);
    out += "{\"served\":" + std::to_string(served);
    out += ",\"waiting\":" + std::to_string(waiting);
    out += ",\"averageDuration\":";
    if (r == Result::OK) jsonNumber(out, avg); else out += "null";
    out += ",\"code\":";
    jsonString(out, resultCode(r));
    out += '}';
}

void appendState(std::string& out, const DeskState& d) {
    out += "{\"current\":";
    if (d.hasCurrent) jsonVisitor(out, d.current); else out += "null";
    out += ",\"priorityStreak\":" + std::to_string(d.priorityStreak);
    out += ",\"nextId\":" + std::to_string(d.nextId);
    out += ",\"priority\":";
    appendQueue(out, d.priority);
    out += ",\"regular\":";
    appendQueue(out, d.regular);
    out += ",\"served\":";
    appendServed(out, d.served);
    out += ",\"stats\":";
    appendStats(out, d);
    out += '}';
}

// Splits console output of the core into a JSON array of lines.
void appendLines(std::string& out, const std::string& text) {
    out += '[';
    bool first = true;
    std::string::size_type start = 0;
    while (start < text.size()) {
        std::string::size_type end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        if (!first) out += ',';
        jsonString(out, text.substr(start, end - start));
        first = false;
        start = end + 1;
    }
    out += ']';
}

// ---------- Responses ----------

void send(Response& res, int status, const std::string& body) {
    res.status = status;
    res.set_content(body, "application/json; charset=utf-8");
}

void sendError(Response& res, int status, const char* code, const std::string& message) {
    std::string body = "{\"ok\":false,\"code\":";
    jsonString(body, code);
    body += ",\"message\":";
    jsonString(body, message);
    body += '}';
    send(res, status, body);
}

int statusFor(Result r) {
    switch (r) {
        case Result::OK:                 return 200;
        case Result::NotWaiting:         return 404;
        case Result::NameEmpty:
        case Result::NameTooLong:
        case Result::NameBadChars:
        case Result::DurationOutOfRange: return 422;
        case Result::QueuesEmpty:
        case Result::NoCurrent:
        case Result::NothingToReturn:
        case Result::NoDurationData:     return 409;
    }
    return 500;
}

void sendResult(Response& res, Result r) {
    sendError(res, statusFor(r), resultCode(r), resultMessage(r));
}

// {"ok":true, <extra>, "state":{...}}
void sendOk(Response& res, int status, const std::string& extra, const DeskState& d) {
    std::string body = "{\"ok\":true";
    if (!extra.empty()) {
        body += ',';
        body += extra;
    }
    body += ",\"state\":";
    appendState(body, d);
    body += '}';
    send(res, status, body);
}

std::string visitorField(const Visitor& v) {
    std::string s = "\"visitor\":";
    jsonVisitor(s, v);
    return s;
}

// ---------- Request parsing ----------

bool readBody(const Request& req, Response& res, JsonObject& obj) {
    if (!parseFlatObject(req.body, obj)) {
        sendError(res, 400, "BadJson", "Body must be a flat JSON object.");
        return false;
    }
    return true;
}

// Ticket number from the URL, parsed by the core's own parseInt.
bool readId(const Request& req, Response& res, int& id) {
    if (!parseInt(req.matches[1].str(), id)) {
        sendError(res, 400, "BadId", "Ticket number must be an integer.");
        return false;
    }
    return true;
}

// Visitor waiting in one of the queues (used to attach name/type to X2's ticket numbers).
const Visitor* findWaiting(const DeskState& d, int id) {
    for (const QNode* n = d.priority.head; n != nullptr; n = n->next) {
        if (n->data.id == id) return &n->data;
    }
    for (const QNode* n = d.regular.head; n != nullptr; n = n->next) {
        if (n->data.id == id) return &n->data;
    }
    return nullptr;
}

void appendTypeStats(std::string& out, const DeskState& d, VisitorType type) {   // X3
    int served = 0;
    double avg = 0.0;
    const Result r = getTypeStats(d, type, served, avg);
    out += "{\"served\":" + std::to_string(served);
    out += ",\"averageDuration\":";
    if (r == Result::OK) jsonNumber(out, avg); else out += "null";
    out += ",\"code\":";
    jsonString(out, resultCode(r));
    out += '}';
}

}  // namespace

void registerRoutes(httplib::Server& svr, SessionStore& api) {
    // Full in-memory state: current visitor, both queues, served stack, 3:1 counter, stats.
    svr.Get("/api/state", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::string body = "{\"ok\":true,\"state\":";
        appendState(body, desk);
        body += '}';
        send(res, 200, body);
    });

    // F01 registerVisitor. Body: {"name": "...", "type": "REGULAR" | "PRIORITY"}
    svr.Post("/api/visitors", [&api](const Request& req, Response& res) {
        JsonObject obj;
        if (!readBody(req, res, obj)) return;
        const JsonField* name = findField(obj, "name");
        const JsonField* type = findField(obj, "type");
        if (name == nullptr || name->kind != JsonKind::String) {
            sendError(res, 400, "BadRequest", "Field \"name\" (string) is required.");
            return;
        }
        if (type == nullptr || type->kind != JsonKind::String ||
            (type->text != "REGULAR" && type->text != "PRIORITY")) {
            sendError(res, 400, "BadRequest", "Field \"type\" must be \"REGULAR\" or \"PRIORITY\".");
            return;
        }
        const VisitorType vt = type->text == "PRIORITY" ? VisitorType::PRIORITY : VisitorType::REGULAR;

        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        if (desk.nextId > api.cfg.maxTicketsPerSession) {   // bounds the memory one session can use
            sendError(res, 429, "TicketLimit", "This session reached its ticket limit (" +
                      std::to_string(api.cfg.maxTicketsPerSession) + "). It resets after 60 idle minutes.");
            return;
        }
        Visitor out;
        const Result r = registerVisitor(desk, name->text, vt, out);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 201, visitorField(out), desk);
    });

    // F02 showQueues: structured queues plus the core's own text output.
    svr.Get("/api/queues", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::ostringstream os;
        showQueues(desk, os);
        std::string extra = "\"text\":";
        jsonString(extra, os.str());
        extra += ",\"priority\":";
        appendQueue(extra, desk.priority);
        extra += ",\"regular\":";
        appendQueue(extra, desk.regular);
        sendOk(res, 200, extra, desk);
    });

    // F03 callNext
    svr.Post("/api/call-next", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        Visitor out;
        const Result r = callNext(desk, out);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 200, visitorField(out), desk);
    });

    // F04 peopleAhead
    svr.Get(R"(/api/visitors/([^/]+)/ahead)", [&api](const Request& req, Response& res) {
        int id = 0;
        if (!readId(req, res, id)) return;
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        int ahead = 0;
        const Result r = peopleAhead(desk, id, ahead);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 200, "\"id\":" + std::to_string(id) + ",\"ahead\":" + std::to_string(ahead), desk);
    });

    // X4 findVisitorById. Splits the core line "#<id> <name> (<TYPE>) - <status>".
    svr.Get(R"(/api/visitors/([^/]+))", [&api](const Request& req, Response& res) {
        int id = 0;
        if (!readId(req, res, id)) return;
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::ostringstream os;
        const int found = findVisitorById(desk, id, os);
        std::string line = os.str();
        if (!line.empty() && line.back() == '\n') line.pop_back();
        if (found == 0) {
            sendError(res, 404, "NotFound", line);
            return;
        }
        const std::string::size_type dash = line.rfind(" - ");
        const std::string::size_type paren = line.rfind(" (", dash);
        const std::string::size_type space = line.find(' ');
        if (dash == std::string::npos || paren == std::string::npos || space == std::string::npos || space > paren) {
            sendError(res, 500, "BadCoreOutput", "Unexpected output from findVisitorById.");
            return;
        }
        std::string extra = "\"visitor\":{\"id\":" + std::to_string(id) + ",\"name\":";
        jsonString(extra, line.substr(space + 1, paren - space - 1));
        extra += ",\"type\":";
        jsonString(extra, line.substr(paren + 2, dash - paren - 3));
        extra += "},\"status\":";
        jsonString(extra, line.substr(dash + 3));
        extra += ",\"text\":";
        jsonString(extra, line);
        sendOk(res, 200, extra, desk);
    });

    // X1 estimateWait. NoDurationData is not an error: ahead is known, estimatedMinutes is null.
    svr.Get(R"(/api/visitors/([^/]+)/wait)", [&api](const Request& req, Response& res) {
        int id = 0;
        if (!readId(req, res, id)) return;
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        int ahead = 0;
        double minutes = 0.0;
        const Result r = estimateWait(desk, id, ahead, minutes);
        if (r != Result::OK && r != Result::NoDurationData) return sendResult(res, r);
        std::string extra = "\"id\":" + std::to_string(id) + ",\"ahead\":" + std::to_string(ahead);
        extra += ",\"estimatedMinutes\":";
        if (r == Result::OK) jsonNumber(extra, minutes); else extra += "null";
        extra += ",\"code\":";
        jsonString(extra, resultCode(r));
        sendOk(res, 200, extra, desk);
    });

    // X2 forecastCalls. Query: ?limit=1..100 (default 10, as in the console). Read-only simulation.
    svr.Get("/api/forecast", [&api](const Request& req, Response& res) {
        int limit = 10;
        if (req.has_param("limit") && (!parseInt(req.get_param_value("limit"), limit) || limit < 1 || limit > 100)) {
            sendError(res, 400, "BadRequest", "Query parameter \"limit\" must be an integer from 1 to 100.");
            return;
        }
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::ostringstream os;
        const int count = forecastCalls(desk, limit, os);
        const std::string text = os.str();   // "2, 4, 5"

        std::string extra = "\"limit\":" + std::to_string(limit);
        extra += ",\"count\":" + std::to_string(count);
        extra += ",\"waiting\":" + std::to_string(desk.priority.size + desk.regular.size);
        extra += ",\"text\":";
        jsonString(extra, text);
        extra += ",\"upcoming\":[";
        std::string::size_type start = 0;
        int position = 0;
        while (start < text.size()) {
            std::string::size_type end = text.find(',', start);
            if (end == std::string::npos) end = text.size();
            int id = 0;
            const Visitor* v = parseInt(text.substr(start, end - start), id) ? findWaiting(desk, id) : nullptr;
            if (v == nullptr) {
                sendError(res, 500, "BadCoreOutput", "Unexpected output from forecastCalls.");
                return;
            }
            if (position > 0) extra += ',';
            extra += "{\"position\":" + std::to_string(++position) + ",\"visitor\":";
            jsonVisitor(extra, *v);
            extra += '}';
            start = end + 1;
        }
        extra += ']';
        sendOk(res, 200, extra, desk);
    });

    // X3 getTypeStats for both types.
    svr.Get("/api/stats/by-type", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::string extra = "\"byType\":{\"PRIORITY\":";
        appendTypeStats(extra, desk, VisitorType::PRIORITY);
        extra += ",\"REGULAR\":";
        appendTypeStats(extra, desk, VisitorType::REGULAR);
        extra += '}';
        sendOk(res, 200, extra, desk);
    });

    // F05 cancelTicket
    svr.Delete(R"(/api/visitors/([^/]+))", [&api](const Request& req, Response& res) {
        int id = 0;
        if (!readId(req, res, id)) return;
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        const Result r = cancelTicket(desk, id);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 200, "\"id\":" + std::to_string(id), desk);
    });

    // F06 findVisitors. Query: ?q=<part of name>. Returns the core's match lines.
    svr.Get("/api/search", [&api](const Request& req, Response& res) {
        if (!req.has_param("q")) {
            sendError(res, 400, "BadRequest", "Query parameter \"q\" is required.");
            return;
        }
        const std::string part = req.get_param_value("q");
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::ostringstream os;
        const int found = findVisitors(desk, part, os);
        std::string extra = "\"query\":";
        jsonString(extra, part);
        extra += ",\"count\":" + std::to_string(found);
        extra += ",\"matches\":";
        appendLines(extra, found > 0 ? os.str() : std::string());
        extra += ",\"text\":";
        jsonString(extra, os.str());
        sendOk(res, 200, extra, desk);
    });

    // F07 recordDuration. Body: {"minutes": <integer>}
    svr.Post("/api/current/duration", [&api](const Request& req, Response& res) {
        JsonObject obj;
        if (!readBody(req, res, obj)) return;
        const JsonField* minutes = findField(obj, "minutes");
        int value = 0;
        if (minutes == nullptr || minutes->kind != JsonKind::Number || !parseInt(minutes->text, value)) {
            sendError(res, 400, "BadRequest", "Field \"minutes\" (integer) is required.");
            return;
        }
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        const Result r = recordDuration(desk, value);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 200, "\"minutes\":" + std::to_string(value), desk);
    });

    // F08 getStats (NoDurationData is not an error: averageDuration is null)
    svr.Get("/api/stats", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        std::string extra = "\"stats\":";
        appendStats(extra, desk);
        sendOk(res, 200, extra, desk);
    });

    // F09 postponeCurrent
    svr.Post("/api/current/postpone", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        Visitor out;
        const Result r = postponeCurrent(desk, out);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 200, visitorField(out), desk);
    });

    // F10 returnLastServed
    svr.Post("/api/served/return", [&api](const Request& req, Response& res) {
        SessionLease lease(api, req, res);
        if (!lease) return;
        DeskState& desk = lease.desk();
        Visitor out;
        const Result r = returnLastServed(desk, out);
        if (r != Result::OK) return sendResult(res, r);
        sendOk(res, 200, visitorField(out), desk);
    });
}
