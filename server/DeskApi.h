/*
/  JSON HTTP API over the core: every handler calls the real core function (F01-F10)
/  on one in-memory DeskState. Handlers are serialized with a mutex because
/  cpp-httplib serves requests from a thread pool and the core is not thread-safe.
*/

#pragma once
#include <mutex>

#include "DeskState.h"

namespace httplib { class Server; }

struct DeskApi {
    DeskState desk;
    std::mutex lock;
};

void registerRoutes(httplib::Server& svr, DeskApi& api);
