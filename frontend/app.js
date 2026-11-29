// QueueDesk dashboard. The backend state is the only source of truth:
// every successful API response carries the full state, which is rendered as-is.
// No queue logic runs here — order, the 3:1 rule and positions all come from the C++ core.
import { api } from "./api.js";

const $ = (id) => document.getElementById(id);
const ui = {
  main: $("main"),
  conn: $("conn"), connText: $("connText"),
  mWaiting: $("mWaiting"), mWaitingSub: $("mWaitingSub"),
  mServed: $("mServed"), mServedSub: $("mServedSub"),
  mAvg: $("mAvg"), mAvgSub: $("mAvgSub"),
  mStreak: $("mStreak"), streakBar: $("streakBar"),
  currentSlot: $("currentSlot"), currentPill: $("currentPill"),
  priorityList: $("priorityList"), regularList: $("regularList"), servedList: $("servedList"),
  priorityCount: $("priorityCount"), regularCount: $("regularCount"), servedCount: $("servedCount"),
  callNextBtn: $("callNextBtn"), postponeBtn: $("postponeBtn"), returnBtn: $("returnBtn"),
  durationForm: $("durationForm"), durationInput: $("durationInput"), durationBtn: $("durationBtn"), durationHint: $("durationHint"),
  searchForm: $("searchForm"), searchInput: $("searchInput"), searchBtn: $("searchBtn"), searchList: $("searchList"),
  lookupForm: $("lookupForm"), lookupInput: $("lookupInput"), lookupBtn: $("lookupBtn"), lookupResult: $("lookupResult"), lookupPop: $("lookupPop"),
  queuesNote: $("queuesNote"),
  upcomingList: $("upcomingList"), upcomingCount: $("upcomingCount"), upcomingNote: $("upcomingNote"), typeStats: $("typeStats"),
  newTicketBtn: $("newTicketBtn"),
  modal: $("ticketModal"), ticketForm: $("ticketForm"), ticketName: $("ticketName"),
  ticketError: $("ticketError"), ticketSubmit: $("ticketSubmit"),
  toasts: $("toasts"),
};

const POLL_ONLINE_MS = 2500;
const POLL_OFFLINE_MS = 4000;
const reduceMotion = window.matchMedia("(prefers-reduced-motion: reduce)").matches;

let state = null;        // last state received from the server
let stateKey = "";       // its JSON, to skip identical re-renders
let loaded = false;      // first state received
let mutating = false;    // one state-changing request at a time (duplicate-click guard)
let requestSeq = 0;      // order of requests, so a slow poll can't overwrite newer state
let appliedSeq = 0;
let callOrder = { key: "", byId: new Map() };   // call order from the core's forecast (X2) for the state with this key

// ---------- Helpers ----------

const esc = (s) => String(s).replace(/[&<>"']/g, (c) =>
  ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
const plural = (n, one, many) => `${n} ${n === 1 ? one : many}`;
const label = (v) => `#${v.id} ${v.name}`;

function toast(message, isError = false) {
  const t = document.createElement("div");
  t.className = "toast" + (isError ? " is-error" : "");
  t.setAttribute("role", isError ? "alert" : "status");
  t.textContent = message;
  ui.toasts.append(t);
  while (ui.toasts.children.length > 4) ui.toasts.firstElementChild.remove();
  setTimeout(() => {
    t.classList.add("is-out");
    setTimeout(() => t.remove(), 250);
  }, isError ? 5000 : 2800);
}

function setConnection(kind) {
  const text = { connecting: "Connecting…", online: "Connected", offline: "Server offline" }[kind];
  ui.conn.dataset.state = kind;
  ui.connText.textContent = text;
  if (!loaded) {
    const msg = kind === "offline" ? "Waiting for the server…" : "Loading…";
    for (const list of [ui.priorityList, ui.regularList, ui.servedList, ui.upcomingList]) list.innerHTML = `<li class="empty">${msg}</li>`;
    ui.typeStats.innerHTML = `<div class="empty">${msg}</div>`;
    ui.currentSlot.innerHTML = `<div class="current-empty">${msg}</div>`;
  }
}

// Network failure -> offline; any HTTP answer (even an error) means the server is up.
function noteError(err) {
  setConnection(err.network ? "offline" : "online");
}

// ---------- Rendering ----------

// Predicted global call order (1 = called next) from /api/forecast, styled like Upcoming visitors.
function orderCircle(id) {
  const pos = callOrder.key === stateKey ? callOrder.byId.get(id) : undefined;
  return pos
    ? `<span class="pos" title="Call order ${pos}" aria-label="Call order ${pos}">${pos}</span>`
    : `<span class="pos" aria-hidden="true"></span>`;
}

function renderQueues(s) {
  ui.priorityList.innerHTML = queueRows(s.priority, "PRIORITY");
  ui.regularList.innerHTML = queueRows(s.regular, "REGULAR");
}

function queueRows(list, queueName) {
  if (list.length === 0) return `<li class="empty">${queueName} queue is empty</li>`;
  return list.map((v, i) => `
    <li class="row" data-ticket="${v.id}">
      ${orderCircle(v.id)}
      <span class="ticket">#${v.id}</span>
      <span class="name" title="${esc(v.name)}">${esc(v.name)}</span>
      <button class="btn btn-danger-ghost icon-only" type="button" data-mut data-cancel="${v.id}"
              title="Cancel ticket #${v.id}" aria-label="Cancel ticket #${v.id}"${mutating ? " disabled" : ""}>
        <svg><use href="#i-x"/></svg>
      </button>
    </li>`).join("");
}

function servedRows(list) {
  if (list.length === 0) return `<li class="empty">No visitors served yet</li>`;
  return list.map((v, i) => `
    <li class="row${i === 0 ? " is-top" : ""}" data-ticket="${v.id}">
      <span class="ticket">#${v.id}</span>
      <span class="name" title="${esc(v.name)}">${esc(v.name)}</span>
      <span><span class="badge badge-${v.type}">${v.type}</span></span>
      <span class="dur${v.hasDuration ? "" : " none"}">${v.hasDuration ? `${v.duration} min` : "not recorded"}</span>
    </li>`).join("");
}

function currentCard(v) {
  if (!v) {
    return `<div class="current-empty"><strong>Window is free</strong>Call next to invite a visitor.</div>`;
  }
  return `
    <div class="current" data-ticket="${v.id}">
      <div class="ticket-no">#${v.id}</div>
      <div class="who">
        <div class="name" title="${esc(v.name)}">${esc(v.name)}</div>
        <span class="badge">${v.type}</span>
      </div>
    </div>`;
}

function render(s) {
  const { stats } = s;

  ui.mWaiting.textContent = stats.waiting;
  ui.mWaitingSub.textContent = `${s.priority.length} priority · ${s.regular.length} regular`;

  const timed = s.served.filter((v) => v.hasDuration).length;
  ui.mServed.textContent = stats.served;
  ui.mServedSub.textContent = stats.served === 0 ? "None yet" : `${timed} with recorded duration`;
  ui.mServedSub.classList.toggle("is-muted", stats.served === 0);

  if (stats.averageDuration === null) {
    ui.mAvg.textContent = "–";
    ui.mAvgSub.textContent = "No durations recorded";
    ui.mAvgSub.classList.add("is-muted");
  } else {
    ui.mAvg.innerHTML = `${stats.averageDuration.toFixed(1)}<small>min</small>`;
    ui.mAvgSub.textContent = `Over ${plural(timed, "timed visit", "timed visits")}`;
    ui.mAvgSub.classList.remove("is-muted");
  }

  const streak = s.priorityStreak;
  ui.mStreak.textContent = streak;
  [...ui.streakBar.children].forEach((bar, i) => bar.classList.toggle("on", i < streak));
  ui.streakBar.classList.toggle("full", streak >= 3);
  ui.streakBar.parentElement.title = `${streak} PRIORITY call(s) in a row`;

  ui.currentSlot.innerHTML = currentCard(s.current);
  ui.currentPill.textContent = s.current ? "Serving" : "Free";
  ui.currentPill.classList.toggle("is-busy", !!s.current);

  renderQueues(s);
  ui.queuesNote.textContent = stats.waiting === 0 ? "" : `${stats.waiting} waiting`;
  ui.servedList.innerHTML = servedRows(s.served);
  ui.priorityCount.textContent = s.priority.length;
  ui.regularCount.textContent = s.regular.length;
  ui.servedCount.textContent = s.served.length;
}

// ---------- Ticket movement animation (FLIP across zones) ----------

function snapshot() {
  const map = new Map();
  for (const node of document.querySelectorAll("[data-ticket]")) {
    map.set(node.dataset.ticket, { node, rect: node.getBoundingClientRect(), zone: node.closest("[data-zone]")?.dataset.zone });
  }
  return map;
}

function flyClone(node, from, to) {
  const clone = node.cloneNode(true);
  clone.classList.add("ghost");
  clone.removeAttribute("data-ticket");
  Object.assign(clone.style, { left: `${to.left}px`, top: `${to.top}px`, width: `${to.width}px`, height: `${to.height}px`, transformOrigin: "top left" });
  document.body.append(clone);
  node.style.visibility = "hidden";
  const anim = clone.animate([
    { transform: `translate(${from.left - to.left}px, ${from.top - to.top}px) scale(${from.width / to.width}, ${from.height / to.height})`, boxShadow: "0 10px 24px rgba(23,37,71,.25)" },
    { transform: "none", boxShadow: "0 0 0 rgba(23,37,71,0)" },
  ], { duration: 520, easing: "cubic-bezier(.2,.75,.25,1)" });
  const done = () => { clone.remove(); node.style.visibility = ""; };
  anim.onfinish = done;
  anim.oncancel = done;
}

function fadeOut(entry) {
  const { node, rect } = entry;   // the old node is already detached from the page
  node.classList.add("ghost");
  node.removeAttribute("data-ticket");
  Object.assign(node.style, { left: `${rect.left}px`, top: `${rect.top}px`, width: `${rect.width}px`, height: `${rect.height}px` });
  document.body.append(node);
  const anim = node.animate([{ opacity: 1 }, { opacity: 0, transform: "translateX(24px)" }], { duration: 320, easing: "ease-in" });
  anim.onfinish = () => node.remove();
}

function animateFrom(before) {
  if (reduceMotion) return;
  const present = new Set();
  for (const node of document.querySelectorAll("[data-ticket]")) {
    const id = node.dataset.ticket;
    present.add(id);
    const old = before.get(id);
    const rect = node.getBoundingClientRect();
    if (!old) {
      node.animate([{ opacity: 0, transform: "translateY(-8px)" }, { opacity: 1, transform: "none" }], { duration: 300, easing: "ease-out" });
      continue;
    }
    const zone = node.closest("[data-zone]")?.dataset.zone;
    if (zone !== old.zone) {
      flyClone(node, old.rect, rect);
    } else if (Math.abs(old.rect.top - rect.top) > 0.5 || Math.abs(old.rect.left - rect.left) > 0.5) {
      node.animate([{ transform: `translate(${old.rect.left - rect.left}px, ${old.rect.top - rect.top}px)` }, { transform: "none" }],
        { duration: 380, easing: "cubic-bezier(.2,.75,.25,1)" });
    }
  }
  for (const [id, entry] of before) if (!present.has(id)) fadeOut(entry);
}

// Applies a state from the server. `seq` is the order in which the request was sent.
function applyState(next, seq) {
  if (seq < appliedSeq) return;   // an older response arrived late
  appliedSeq = seq;
  const key = JSON.stringify(next);
  if (key === stateKey) return;
  const before = loaded ? snapshot() : new Map();
  state = next;
  stateKey = key;
  render(next);
  if (loaded) animateFrom(before);
  scheduleDerived();   // forecast, stats by type and ticket lookup depend on this state
  if (!loaded) {
    loaded = true;
    ui.main.setAttribute("aria-busy", "false");
    syncControls();
  }
}

// ---------- Requests ----------

function syncControls() {
  const off = !loaded || mutating;
  for (const b of document.querySelectorAll("[data-mut]")) b.disabled = off;
  ui.durationBtn.disabled = off || ui.durationInput.value.trim() === "";
  ui.searchBtn.disabled = !loaded || ui.searchInput.value.trim() === "";
  ui.lookupBtn.disabled = !loaded || ui.lookupInput.value.trim() === "";
}

// Any request that returns state. Mutations are serialized; reads are guarded per button.
async function send(call, { button = null, mutation = false } = {}) {
  if (mutation && mutating) return null;
  if (button?.classList.contains("is-loading")) return null;
  const seq = ++requestSeq;
  if (mutation) { mutating = true; appliedSeq = seq; }
  button?.classList.add("is-loading");
  syncControls();
  try {
    const data = await call();
    setConnection("online");
    // A mutation's response is authoritative: it also invalidates reads still in flight.
    applyState(data.state, mutation ? requestSeq : seq);
    return data;
  } finally {
    if (mutation) mutating = false;
    button?.classList.remove("is-loading");
    syncControls();
  }
}

// Runs a request and reports API errors as toasts.
async function run(call, opts, onOk) {
  try {
    const data = await send(call, opts);
    if (data && onOk) onOk(data);
  } catch (err) {
    noteError(err);
    toast(err.message, true);
  }
}

async function poll() {
  if (!mutating) {
    try {
      const seq = ++requestSeq;
      const data = await api.state();
      setConnection("online");
      applyState(data.state, seq);
    } catch (err) {
      noteError(err);
    }
  }
  setTimeout(poll, ui.conn.dataset.state === "offline" ? POLL_OFFLINE_MS : POLL_ONLINE_MS);
}

// ---------- Actions ----------

const mut = (button) => ({ button, mutation: true });

ui.callNextBtn.addEventListener("click", () =>
  run(api.callNext, mut(ui.callNextBtn), (d) => toast(`Called ${label(d.visitor)}`)));

ui.postponeBtn.addEventListener("click", () =>
  run(api.postpone, mut(ui.postponeBtn), (d) => toast(`${label(d.visitor)} moved to the end of the ${d.visitor.type} queue`)));

ui.returnBtn.addEventListener("click", () =>
  run(api.returnLastServed, mut(ui.returnBtn), (d) => toast(`${label(d.visitor)} returned to the front of the ${d.visitor.type} queue`)));

for (const list of [ui.priorityList, ui.regularList]) {
  list.addEventListener("click", (e) => {
    const btn = e.target.closest("[data-cancel]");
    if (!btn) return;
    const id = btn.dataset.cancel;
    run(() => api.cancel(id), mut(btn), () => toast(`Ticket #${id} cancelled`));
  });
}

ui.durationInput.addEventListener("input", () => {
  ui.durationHint.textContent = "Recorded for the visitor at the window.";
  ui.durationHint.classList.remove("is-error");
  ui.durationInput.removeAttribute("aria-invalid");
  syncControls();
});

ui.durationForm.addEventListener("submit", async (e) => {
  e.preventDefault();
  const raw = ui.durationInput.value.trim();
  const minutes = Number(raw);
  const showHint = (msg) => {
    ui.durationHint.textContent = msg;
    ui.durationHint.classList.add("is-error");
    ui.durationInput.setAttribute("aria-invalid", "true");
  };
  if (raw === "" || !Number.isFinite(minutes)) {
    showHint("Enter the duration as a number of minutes.");
    return;
  }
  const who = state?.current;
  try {
    const data = await send(() => api.recordDuration(minutes), mut(ui.durationBtn));
    if (!data) return;
    ui.durationInput.value = "";
    syncControls();
    toast(`Recorded ${data.minutes} min${who ? ` for ${label(who)}` : ""}`);
  } catch (err) {
    noteError(err);
    showHint(err.message);
    if (err.network) toast(err.message, true);
  }
});

// Search (F06) as autocomplete. Matching (case-insensitive, partial) is done by the core;
// each match line "#<id> <name> (<TYPE>) - <status>" is split only for display.
const SEARCH_DEBOUNCE_MS = 250;
const MATCH_LINE = /^#(\d+) (.+) \((REGULAR|PRIORITY)\) - (.+)$/;
const STATUS = { "waiting": ["Waiting", "st-waiting"], "at the window": ["At the window", "st-window"], "served": ["Served", ""] };
let searchTimer = 0;
let searchToken = 0;     // only the latest request may render (stale results are dropped)
let suggestions = [];
let activeIndex = -1;

function parseMatch(line) {
  const m = MATCH_LINE.exec(line);
  return m ? { id: m[1], name: m[2], type: m[3], status: m[4] } : { name: line };
}

function suggestionItem(v, i) {
  const [statusText, statusClass] = STATUS[v.status] || [v.status || "", ""];
  return `<li role="option" id="suggest-${i}" data-index="${i}" aria-selected="false">` +
    (v.id ? `<span class="ticket">#${v.id}</span>` : "") +
    `<span class="name" title="${esc(v.name)}">${esc(v.name)}</span>` +
    (v.type ? `<span class="badge badge-${v.type}">${v.type}</span>` : "") +
    (statusText ? `<span class="status ${statusClass}">${esc(statusText)}</span>` : "") +
    `</li>`;
}

function openSuggest(html) {
  ui.searchList.innerHTML = html;
  ui.searchList.hidden = false;
  ui.searchInput.setAttribute("aria-expanded", "true");
}

function closeSuggest() {
  searchToken++;
  clearTimeout(searchTimer);
  suggestions = [];
  activeIndex = -1;
  ui.searchList.hidden = true;
  ui.searchList.innerHTML = "";
  ui.searchInput.setAttribute("aria-expanded", "false");
  ui.searchInput.removeAttribute("aria-activedescendant");
}

function setActive(i) {
  activeIndex = i;
  [...ui.searchList.querySelectorAll("[data-index]")].forEach((li, k) => {
    li.classList.toggle("is-active", k === i);
    li.setAttribute("aria-selected", String(k === i));
    if (k === i) li.scrollIntoView({ block: "nearest" });
  });
  if (i >= 0) ui.searchInput.setAttribute("aria-activedescendant", `suggest-${i}`);
  else ui.searchInput.removeAttribute("aria-activedescendant");
}

function pickSuggestion(i) {
  const v = suggestions[i];
  if (!v) return;
  ui.searchInput.value = v.name;
  closeSuggest();
  syncControls();
  ui.searchInput.focus();
}

async function runSearch(q) {
  const token = ++searchToken;
  try {
    const data = await send(() => api.search(q));
    if (token !== searchToken || !data) return;
    suggestions = data.matches.map(parseMatch);
    activeIndex = -1;
    openSuggest(suggestions.length
      ? suggestions.map(suggestionItem).join("")
      : `<li class="note" aria-disabled="true">No matches</li>`);
  } catch (err) {
    if (token !== searchToken) return;
    noteError(err);
    suggestions = [];
    openSuggest(`<li class="note error" aria-disabled="true">${esc(err.message)}</li>`);
  }
}

ui.searchInput.addEventListener("input", () => {
  syncControls();
  const q = ui.searchInput.value.trim();
  closeSuggest();          // also invalidates any request still in flight
  if (q) searchTimer = setTimeout(() => runSearch(q), SEARCH_DEBOUNCE_MS);
});

ui.searchInput.addEventListener("keydown", (e) => {
  const open = !ui.searchList.hidden;
  if (e.key === "Escape") {
    if (open) { e.preventDefault(); closeSuggest(); }
  } else if (open && suggestions.length && (e.key === "ArrowDown" || e.key === "ArrowUp")) {
    e.preventDefault();
    const n = suggestions.length;
    setActive(e.key === "ArrowDown" ? (activeIndex + 1) % n : (activeIndex <= 0 ? n - 1 : activeIndex - 1));
  } else if (e.key === "Enter" && open && activeIndex >= 0) {
    e.preventDefault();
    pickSuggestion(activeIndex);
  }
});

ui.searchList.addEventListener("mousedown", (e) => e.preventDefault());   // keep focus in the input
ui.searchList.addEventListener("click", (e) => {
  const li = e.target.closest("[data-index]");
  if (li) pickSuggestion(Number(li.dataset.index));
});

document.addEventListener("pointerdown", (e) => {
  if (!ui.searchList.hidden && !e.target.closest(".combo")) closeSuggest();
});

// Enter / Find: search immediately, without waiting for the debounce.
ui.searchForm.addEventListener("submit", (e) => {
  e.preventDefault();
  const q = ui.searchInput.value.trim();
  if (!q) return;
  closeSuggest();
  runSearch(q);
});

// ---------- Derived panels: X2 forecast, X3 stats by type, X1+X4+F04 ticket lookup ----------
// All values come from read-only core endpoints; they are re-fetched whenever the state changes.

const FORECAST_LIMIT = 100;  // whole call order (API maximum), used for the queue numbering
const UPCOMING_SHOWN = 10;   // rows in Upcoming visitors, same as the console (kForecastLimit)
const STATUS_LABEL = { "waiting": ["Waiting", "st-waiting"], "at the window": ["At the window", "st-window"], "served": ["Served", ""] };
let derivedTimer = 0;
let forecastToken = 0;
let typeStatsToken = 0;
let lookupToken = 0;
let lookupId = "";           // ticket currently shown in the lookup card

function scheduleDerived() {
  clearTimeout(derivedTimer);
  refreshForecast();   // immediately: the queue numbering depends on it
  derivedTimer = setTimeout(() => {
    refreshTypeStats();
    if (lookupId) runLookup(lookupId, false);
  }, 120);
}

async function refreshForecast() {
  const token = ++forecastToken;
  try {
    const data = await send(() => api.forecast(FORECAST_LIMIT));
    if (token !== forecastToken || !data) return;
    const key = JSON.stringify(data.state);
    if (key === stateKey) {
      callOrder = { key, byId: new Map(data.upcoming.map((u) => [u.visitor.id, u.position])) };
      renderQueues(state);
    }
    const shown = data.upcoming.slice(0, UPCOMING_SHOWN);
    ui.upcomingCount.textContent = shown.length;
    ui.upcomingNote.textContent = data.waiting > shown.length
      ? `Next ${shown.length} of ${data.waiting} waiting` : "Predicted call order";
    ui.upcomingList.innerHTML = shown.length === 0
      ? `<li class="empty">No visitors waiting</li>`
      : shown.map(({ position, visitor: v }) => `
        <li class="row">
          <span class="pos">${position}</span>
          <span class="ticket">#${v.id}</span>
          <span class="name" title="${esc(v.name)}">${esc(v.name)}</span>
          <span class="badge badge-${v.type}">${v.type}</span>
        </li>`).join("");
  } catch (err) {
    if (token !== forecastToken) return;
    noteError(err);
    ui.upcomingList.innerHTML = `<li class="empty error-text">${esc(err.message)}</li>`;
  }
}

function typeRow(type, st) {
  const avg = st.averageDuration === null
    ? `<span class="v na">No data</span>`
    : `<span class="v green">${st.averageDuration.toFixed(1)}<small>min</small></span>`;
  return `<div class="type-row">
      <span><span class="badge badge-${type}">${type}</span></span>
      <span><span class="k">Served</span><span class="v">${st.served}</span></span>
      <span><span class="k">Avg service time</span>${avg}</span>
    </div>`;
}

async function refreshTypeStats() {
  const token = ++typeStatsToken;
  try {
    const data = await send(api.statsByType);
    if (token !== typeStatsToken || !data) return;
    ui.typeStats.innerHTML = typeRow("PRIORITY", data.byType.PRIORITY) + typeRow("REGULAR", data.byType.REGULAR);
  } catch (err) {
    if (token !== typeStatsToken) return;
    noteError(err);
    ui.typeStats.innerHTML = `<div class="panel-error">${esc(err.message)}</div>`;
  }
}

// X4 finds the ticket anywhere; for a waiting ticket F04 gives people ahead and X1 the estimate.
async function runLookup(id, withButton) {
  const token = ++lookupToken;
  try {
    const found = await send(() => api.findById(id), withButton ? { button: ui.lookupBtn } : {});
    if (token !== lookupToken || !found) return;
    const v = found.visitor;
    const [label, cls] = STATUS_LABEL[found.status] || [found.status, ""];
    let html = `<div class="lookup-head">
        <span class="ticket">#${v.id}</span>
        <span class="name" title="${esc(v.name)}">${esc(v.name)}</span>
        <span class="badge badge-${v.type}">${v.type}</span>
        <span class="status-pill ${cls}">${esc(label)}</span>
      </div>`;

    if (found.status === "waiting") {
      const [ahead, wait] = await Promise.allSettled([send(() => api.peopleAhead(id)), send(() => api.estimateWait(id))]);
      if (token !== lookupToken) return;
      const aheadHtml = ahead.status === "fulfilled" && ahead.value
        ? `<span class="v">${ahead.value.ahead}</span>`
        : `<span class="v na">${esc(ahead.reason?.message || "Unavailable")}</span>`;
      let waitHtml;
      let note = "";
      if (wait.status === "fulfilled" && wait.value) {
        if (wait.value.estimatedMinutes === null) {
          waitHtml = `<span class="v na">Unavailable</span>`;
          note = "No service durations recorded yet.";
        } else {
          waitHtml = `<span class="v">~${wait.value.estimatedMinutes.toFixed(1)}<small>min</small></span>`;
        }
      } else {
        waitHtml = `<span class="v na">${esc(wait.reason?.message || "Unavailable")}</span>`;
      }
      html += `<div class="figures">
          <div class="figure"><div class="k">People ahead</div>${aheadHtml}</div>
          <div class="figure"><div class="k">Estimated wait</div>${waitHtml}</div>
        </div>${note ? `<div class="note">${note}</div>` : ""}`;
    }
    ui.lookupResult.innerHTML = html;
    if (lookupId) ui.lookupPop.hidden = false;
  } catch (err) {
    if (token !== lookupToken) return;
    noteError(err);
    ui.lookupResult.innerHTML = `<div class="error">${esc(err.message)}</div>`;
    if (lookupId) ui.lookupPop.hidden = false;
  }
}

ui.lookupInput.addEventListener("input", syncControls);
ui.lookupForm.addEventListener("submit", (e) => {
  e.preventDefault();
  const id = ui.lookupInput.value.trim();
  if (!id) return;
  lookupId = id;
  runLookup(id, true);
});

// The ticket details popover closes on Escape or a click outside; it then stops refreshing.
function closeLookup() {
  if (ui.lookupPop.hidden) return;
  ui.lookupPop.hidden = true;
  lookupId = "";
  lookupToken++;
}
document.addEventListener("pointerdown", (e) => {
  if (!e.target.closest(".lookup-wrap")) closeLookup();
});
ui.lookupForm.addEventListener("keydown", (e) => {
  if (e.key === "Escape") closeLookup();
});

// ---------- Create ticket modal (F01) ----------

let creating = false;

function openModal() {
  ui.ticketForm.reset();
  ui.ticketError.textContent = "";
  ui.ticketName.removeAttribute("aria-invalid");
  ui.modal.showModal();
  ui.ticketName.focus();
}

function closeModal() {
  if (!creating) ui.modal.close();
}

ui.newTicketBtn.addEventListener("click", openModal);
$("ticketClose").addEventListener("click", closeModal);
$("ticketCancel").addEventListener("click", closeModal);
ui.modal.addEventListener("cancel", (e) => { if (creating) e.preventDefault(); });
ui.modal.addEventListener("click", (e) => { if (e.target === ui.modal) closeModal(); });
ui.ticketName.addEventListener("input", () => {
  ui.ticketError.textContent = "";
  ui.ticketName.removeAttribute("aria-invalid");
});

ui.ticketForm.addEventListener("submit", async (e) => {
  e.preventDefault();
  if (creating || mutating) return;
  const name = ui.ticketName.value;   // sent as typed: the core trims and validates it
  const type = new FormData(ui.ticketForm).get("type");
  creating = true;
  ui.ticketError.textContent = "";
  try {
    const data = await send(() => api.createVisitor(name, type), mut(ui.ticketSubmit));
    if (!data) return;
    creating = false;
    ui.modal.close();
    toast(`Ticket #${data.visitor.id} created for ${data.visitor.name} (${data.visitor.type})`);
  } catch (err) {
    noteError(err);
    ui.ticketError.textContent = err.message;
    if (err.code.startsWith("Name")) {
      ui.ticketName.setAttribute("aria-invalid", "true");
      ui.ticketName.focus();
    }
  } finally {
    creating = false;
  }
});

// ---------- Start ----------

ui.priorityList.dataset.zone = "priority";
ui.regularList.dataset.zone = "regular";
ui.currentSlot.dataset.zone = "current";
ui.servedList.dataset.zone = "served";
for (const b of [ui.callNextBtn, ui.postponeBtn, ui.returnBtn, ui.newTicketBtn]) b.dataset.mut = "";
setConnection("connecting");
syncControls();
poll();
