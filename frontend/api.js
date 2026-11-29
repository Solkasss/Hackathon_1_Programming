// QueueDesk API client. Same-origin requests to the C++ server (server/DeskApi.cpp).
// Every successful response is {"ok": true, ..., "state": {...}};
// every failure is {"ok": false, "code": "...", "message": "..."}.

export class ApiError extends Error {
  constructor(message, { status = 0, code = "", network = false } = {}) {
    super(message);
    this.status = status;
    this.code = code;
    this.network = network;
  }
}

async function request(method, path, body) {
  const init = { method, headers: { Accept: "application/json" }, cache: "no-store" };
  if (method === "POST") {
    init.headers["Content-Type"] = "application/json";
    init.body = JSON.stringify(body ?? {});
  }

  let res;
  try {
    res = await fetch(path, init);
  } catch {
    throw new ApiError("Cannot reach the QueueDesk server.", { network: true });
  }

  let data = null;
  try {
    data = await res.json();
  } catch {
    /* non-JSON body: handled below */
  }
  if (!res.ok || !data || data.ok !== true) {
    throw new ApiError(data?.message || `Server error (HTTP ${res.status}).`, {
      status: res.status,
      code: data?.code || "",
    });
  }
  return data;
}

const id = (n) => encodeURIComponent(String(n).trim());

export const api = {
  state: () => request("GET", "/api/state"),                                       // state
  createVisitor: (name, type) => request("POST", "/api/visitors", { name, type }), // F01
  queues: () => request("GET", "/api/queues"),                                     // F02
  callNext: () => request("POST", "/api/call-next"),                               // F03
  peopleAhead: (n) => request("GET", `/api/visitors/${id(n)}/ahead`),              // F04
  cancel: (n) => request("DELETE", `/api/visitors/${id(n)}`),                      // F05
  search: (q) => request("GET", `/api/search?q=${encodeURIComponent(q)}`),         // F06
  recordDuration: (minutes) => request("POST", "/api/current/duration", { minutes }), // F07
  stats: () => request("GET", "/api/stats"),                                       // F08
  postpone: () => request("POST", "/api/current/postpone"),                        // F09
  returnLastServed: () => request("POST", "/api/served/return"),                   // F10
  estimateWait: (n) => request("GET", `/api/visitors/${id(n)}/wait`),             // X1
  forecast: (limit = 10) => request("GET", `/api/forecast?limit=${limit}`),        // X2
  statsByType: () => request("GET", "/api/stats/by-type"),                         // X3
  findById: (n) => request("GET", `/api/visitors/${id(n)}`),                       // X4
};
