// Light / dark theme switch. Purely visual: it does not call the server and does not touch the queue.
// The light theme is the default; the user's choice is remembered in this browser.
(function () {
  var KEY = "queuedesk.theme";
  var root = document.documentElement;
  try {
    if (localStorage.getItem(KEY) === "dark") root.setAttribute("data-theme", "dark");
  } catch (e) { /* storage unavailable: start with the light theme */ }

  document.addEventListener("DOMContentLoaded", function () {
    var btn = document.getElementById("themeBtn");
    if (!btn) return;
    function isDark() { return root.getAttribute("data-theme") === "dark"; }
    function label() {
      var text = isDark() ? "Switch to light theme" : "Switch to dark theme";
      btn.setAttribute("aria-label", text);
      btn.title = text;
    }
    label();
    btn.addEventListener("click", function () {
      if (isDark()) root.removeAttribute("data-theme");
      else root.setAttribute("data-theme", "dark");
      try { localStorage.setItem(KEY, isDark() ? "dark" : "light"); } catch (e) { /* not remembered, still switched */ }
      label();
    });
  });
})();
