// Shared by all pages (load it before i18n.js):
//  - API header for every request to /api/ (CSRF protection, see web_util.h)
//  - navigation bar (one place for all pages: <nav class="nav" data-page="…"></nav>)
//  - toast(): short confirmation at the bottom of the screen
(function () {
    "use strict";

    // --- API header: the controller rejects /api/ calls without "X-DMX" ---
    const origFetch = window.fetch.bind(window);
    window.fetch = function (input, init) {
        const url = typeof input === "string" ? input : (input && input.url) || "";
        if (url.startsWith("/api/") || url.startsWith(location.origin + "/api/")) {
            init = Object.assign({}, init);
            const headers = new Headers(init.headers || (typeof input === "string" ? {} : input.headers));
            headers.set("X-DMX", "1");
            init.headers = headers;
        }
        return origFetch(input, init);
    };

    // --- Navigation ---
    const PAGES = [
        ["home",    "/",          "Live"],
        ["dmx",     "/dmxconfig", "Lampen"],
        ["mh",      "/mh",        "Moving Head"],
        ["chase",   "/lauflicht", "Lauflicht"],
        ["monitor", "/monitor",   "Monitor"],
        ["system",  "/wifi",      "System"],
        ["update",  "/update",    "Update"],
    ];

    function buildNav() {
        const nav = document.querySelector("nav.nav");
        if (!nav) return;
        const page = nav.dataset.page;
        nav.innerHTML = "";
        const logo = document.createElement("img");
        logo.src = "/logo.svg";
        logo.className = "nav-logo";
        logo.alt = "";
        nav.appendChild(logo);
        const links = document.createElement("div");
        links.className = "nav-links";
        PAGES.forEach(([id, href, label]) => {
            const a = document.createElement("a");
            a.href = href;
            a.textContent = label;
            if (id === page) a.className = "active";
            links.appendChild(a);
        });
        nav.appendChild(links);
    }

    // --- Toast ---
    let toastTimer = null;
    window.toast = function (msg, isError) {
        let el = document.getElementById("toast");
        if (!el) {
            el = document.createElement("div");
            el.id = "toast";
            document.body.appendChild(el);
        }
        el.textContent = window.t ? window.t(msg) : msg;
        el.className = "show" + (isError ? " error" : "");
        clearTimeout(toastTimer);
        toastTimer = setTimeout(() => el.className = "", 2500);
    };

    // Runs before i18n.js (same event, registered first) → the nav gets translated too
    if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", buildNav);
    else buildNav();
})();
