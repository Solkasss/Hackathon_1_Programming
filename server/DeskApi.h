/*
/  JSON HTTP API over the core: every handler calls the real core function
/  (F01-F10, X1-X4) on the DeskState of the caller's session (see Sessions.h).
/  A SessionLease serializes handlers, because cpp-httplib serves requests from a
/  thread pool and the core is not thread-safe.
*/

#pragma once
#include "Sessions.h"

namespace httplib { class Server; }

void registerRoutes(httplib::Server& svr, SessionStore& api);
