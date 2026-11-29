#include "Sessions.h"

#include <cstdio>
#include <random>

#include "httplib.h"
#include "Json.h"

namespace {

const char* COOKIE_NAME = "qd_sid";
const std::string::size_type ID_BYTES = 32;   // 256-bit session id, 64 hex characters

using Clock = std::chrono::steady_clock;

// Cryptographic randomness: /dev/urandom, or std::random_device where that file does not exist.
bool randomId(std::string& out) {
    unsigned char buf[ID_BYTES];
    bool ok = false;
    if (std::FILE* f = std::fopen("/dev/urandom", "rb")) {
        ok = std::fread(buf, 1, ID_BYTES, f) == ID_BYTES;
        std::fclose(f);
    }
    if (!ok) {
        try {
            std::random_device rd;
            for (std::string::size_type i = 0; i < ID_BYTES; ++i) buf[i] = static_cast<unsigned char>(rd() & 0xFF);
            ok = true;
        } catch (...) {
            return false;
        }
    }
    static const char* HEX = "0123456789abcdef";
    out.clear();
    for (std::string::size_type i = 0; i < ID_BYTES; ++i) {
        out += HEX[buf[i] >> 4];
        out += HEX[buf[i] & 0x0F];
    }
    return true;
}

bool isValidId(const std::string& id) {
    if (id.size() != ID_BYTES * 2) return false;
    for (std::string::size_type i = 0; i < id.size(); ++i) {
        const char c = id[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
    return true;
}

// Value of our cookie in a "Cookie: a=1; qd_sid=...; b=2" header, or "".
std::string cookieValue(const std::string& header) {
    const std::string key = std::string(COOKIE_NAME) + "=";
    std::string::size_type pos = 0;
    while (pos < header.size()) {
        while (pos < header.size() && (header[pos] == ' ' || header[pos] == ';')) ++pos;
        std::string::size_type end = header.find(';', pos);
        if (end == std::string::npos) end = header.size();
        if (header.compare(pos, key.size(), key) == 0) return header.substr(pos + key.size(), end - pos - key.size());
        pos = end;
    }
    return "";
}

bool expired(const SessionStore& store, const Session* s, Clock::time_point now) {
    return now - s->lastSeen >= std::chrono::seconds(store.cfg.ttlSeconds);
}

void freeSession(Session* s) {
    destroyDesk(s->desk);   // existing core cleanup: frees every queue and stack node
    delete s;
}

// Caller holds store.lock. Returns how many sessions were freed.
int removeExpiredLocked(SessionStore& store, Clock::time_point now) {
    int removed = 0;
    Session* prev = nullptr;
    Session* cur = store.head;
    while (cur != nullptr) {
        Session* next = cur->next;
        if (expired(store, cur, now)) {
            if (prev == nullptr) store.head = next; else prev->next = next;
            freeSession(cur);
            --store.count;
            ++removed;
        } else {
            prev = cur;
        }
        cur = next;
    }
    return removed;
}

void sweeperLoop(SessionStore* store) {
    long interval = store->cfg.ttlSeconds / 4;
    if (interval < 1) interval = 1;
    if (interval > 60) interval = 60;
    std::unique_lock<std::mutex> lk(store->lock);
    while (!store->stopping) {
        store->wake.wait_for(lk, std::chrono::seconds(interval));
        if (store->stopping) break;
        removeExpiredLocked(*store, Clock::now());
    }
}

void writeError(httplib::Response& res, int status, const char* code, const char* message) {
    std::string body = "{\"ok\":false,\"code\":";
    jsonString(body, code);
    body += ",\"message\":";
    jsonString(body, message);
    body += '}';
    res.status = status;
    res.set_content(body, "application/json; charset=utf-8");
}

}  // namespace

void startSessions(SessionStore& store, const SessionConfig& cfg) {
    store.cfg = cfg;
    store.stopping = false;
    store.sweeper = std::thread(sweeperLoop, &store);
}

void stopSessions(SessionStore& store) {
    {
        std::lock_guard<std::mutex> lk(store.lock);
        store.stopping = true;
    }
    store.wake.notify_all();
    if (store.sweeper.joinable()) store.sweeper.join();

    std::lock_guard<std::mutex> lk(store.lock);
    while (store.head != nullptr) {
        Session* next = store.head->next;
        freeSession(store.head);
        store.head = next;
    }
    store.count = 0;
}

int sessionCount(SessionStore& store) {
    std::lock_guard<std::mutex> lk(store.lock);
    return store.count;
}

SessionLease::SessionLease(SessionStore& store, const httplib::Request& req, httplib::Response& res)
    : guard_(store.lock) {
    const Clock::time_point now = Clock::now();
    const std::string id = cookieValue(req.get_header_value("Cookie"));

    if (isValidId(id)) {
        Session* prev = nullptr;
        for (Session* s = store.head; s != nullptr; prev = s, s = s->next) {
            if (s->id != id) continue;
            if (expired(store, s, now)) {   // expired but not swept yet: drop it, start fresh below
                if (prev == nullptr) store.head = s->next; else prev->next = s->next;
                freeSession(s);
                --store.count;
                break;
            }
            s->lastSeen = now;
            session_ = s;
            return;
        }
    }

    // Unknown, expired or missing id: always issue a new id (never adopt one chosen by the client).
    if (store.count >= store.cfg.maxSessions) removeExpiredLocked(store, now);
    if (store.count >= store.cfg.maxSessions) {
        res.set_header("Retry-After", "60");
        writeError(res, 503, "TooManySessions", "Too many active sessions. Try again later.");
        return;
    }
    std::string newId;
    if (!randomId(newId)) {
        writeError(res, 503, "NoRandomness", "Cannot create a session right now.");
        return;
    }
    Session* s = new Session;
    s->id = newId;
    s->lastSeen = now;
    s->next = store.head;
    store.head = s;
    ++store.count;
    session_ = s;

    std::string cookie = std::string(COOKIE_NAME) + "=" + newId + "; Path=/; HttpOnly; SameSite=Strict";
    if (store.cfg.secureCookie) cookie += "; Secure";
    res.set_header("Set-Cookie", cookie);
}
