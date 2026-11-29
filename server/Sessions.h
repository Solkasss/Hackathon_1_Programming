/*
/  Anonymous per-browser sessions: each session owns its own DeskState (queues, ticket
/  numbers, served stack, 3:1 counter). Sessions are kept in a hand-made singly linked
/  list (no STL containers), identified by a random 256-bit id stored in an HttpOnly cookie.
/
/  Thread safety: one store mutex guards the list and every desk. A SessionLease holds it
/  for the whole request, so the core (which is not thread-safe) never runs concurrently.
/  A background thread frees sessions idle for longer than the TTL via destroyDesk().
*/

#pragma once
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include "DeskState.h"

namespace httplib { struct Request; struct Response; }

struct SessionConfig {
    int maxSessions = 200;            // active sessions at once
    int maxTicketsPerSession = 500;   // tickets one session may issue (bounds its nodes)
    long ttlSeconds = 3600;           // idle time before a session is freed
    bool secureCookie = false;        // add "Secure" (HTTPS deployments)
};

struct Session {
    std::string id;
    DeskState desk;
    std::chrono::steady_clock::time_point lastSeen;
    Session* next = nullptr;
};

struct SessionStore {
    SessionConfig cfg;
    std::mutex lock;
    Session* head = nullptr;
    int count = 0;

    std::thread sweeper;
    std::condition_variable wake;
    bool stopping = false;

    SessionStore() = default;
    SessionStore(const SessionStore&) = delete;
    SessionStore& operator=(const SessionStore&) = delete;
};

void startSessions(SessionStore& store, const SessionConfig& cfg);   // starts the expiry thread
void stopSessions(SessionStore& store);                              // stops it and frees every session
int sessionCount(SessionStore& store);

// Finds the caller's session from the cookie, or creates a new empty one and sets the cookie.
// On failure (session limit, no randomness) it writes a JSON error to `res` and is false.
class SessionLease {
public:
    SessionLease(SessionStore& store, const httplib::Request& req, httplib::Response& res);
    explicit operator bool() const { return session_ != nullptr; }
    DeskState& desk() { return session_->desk; }

private:
    std::unique_lock<std::mutex> guard_;
    Session* session_ = nullptr;
};
