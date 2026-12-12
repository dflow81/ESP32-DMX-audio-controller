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
        ["pads",    "/pads",      "Tasten"],
        ["dmx",     "/dmxconfig", "Lampen"],
        ["mh",      "/mh",        "Moving Head"],
        ["chase",   "/lauflicht", "Lauflicht"],
        ["monitor", "/monitor",   "Monitor"],
        ["system",  "/wifi",      "System"],
        ["update",  "/update",    "Update"],
    ];

    // Moving head entry only when one is set up (remembered so the menu doesn't jump on load)
    const MH_KEY = "dmx.hasMH";
    function updateMhLink(nav, page) {
        const link = nav.querySelector('a[data-id="mh"]');
        const apply = has => { if (link) link.hidden = !has && page !== "mh"; };
        apply(localStorage.getItem(MH_KEY) !== "0");
        fetch("/api/fixtures").then(r => r.json()).then(list => {
            const has = Array.isArray(list) && list.length > 0;
            localStorage.setItem(MH_KEY, has ? "1" : "0");
            apply(has);
        }).catch(() => {});
    }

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

        // Phones: name of the current page + ☰ button, the links open below as a grid
        const current = PAGES.find(p => p[0] === page);
        const cur = document.createElement("span");
        cur.className = "nav-current";
        cur.textContent = current ? current[2] : "";
        nav.appendChild(cur);
        const toggle = document.createElement("button");
        toggle.type = "button";
        toggle.className = "nav-toggle";
        toggle.textContent = "☰";
        toggle.setAttribute("aria-label", "Menü");
        toggle.setAttribute("aria-expanded", "false");
        toggle.onclick = () => {
            const open = nav.classList.toggle("open");
            toggle.setAttribute("aria-expanded", open ? "true" : "false");
        };
        nav.appendChild(toggle);

        const links = document.createElement("div");
        links.className = "nav-links";
        PAGES.forEach(([id, href, label]) => {
            const a = document.createElement("a");
            a.href = href;
            a.textContent = label;
            a.dataset.id = id;
            if (id === page) a.className = "active";
            links.appendChild(a);
        });
        nav.appendChild(links);
        updateMhLink(nav, page);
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

    // --- api(): fetch for actions – shows a message when the controller refuses or is unreachable ---
    // Resolves to the Response when ok, otherwise null (the message was already shown).
    // 409 = the list was changed on another device: the controller's text says what to do.
    window.api = function (url, init, errMsg) {
        return fetch(url, init).then(async r => {
            if (r.ok) return r;
            let txt = "";
            if (r.status === 409) { try { txt = await r.text(); } catch (e) {} }
            window.toast(txt || errMsg || "Der Controller hat die Aktion abgelehnt.", true);
            return null;
        }).catch(() => {
            window.toast("Keine Verbindung zum Controller.", true);
            return null;
        });
    };

    // --- watchRev(): notice changes made on another device (pages without live connection) ---
    // cb(info) is called when /api/rev changed; not while the user is typing in a field
    // (then it is tried again later). Only polls while the page is visible.
    window.watchRev = function (cb) {
        let known = null, pending = null, busy = false;
        const typing = () => {
            const a = document.activeElement;
            return a && /^(INPUT|SELECT|TEXTAREA)$/.test(a.tagName) && a.type !== "range" && a.type !== "button";
        };
        const check = () => {
            if (document.hidden || busy) return;
            busy = true;
            fetch("/api/rev", { cache: "no-store" }).then(r => r.json()).then(info => {
                if (known === null) known = info;
                else if (info.rev !== known.rev) pending = info;
                if (pending && !typing()) {
                    const prev = known;
                    known = pending;
                    pending = null;
                    cb(known, prev);
                }
            }).catch(() => {}).finally(() => busy = false);
        };
        check();
        setInterval(check, 3000);
        document.addEventListener("visibilitychange", check);
        // Own changes also count up: call this after loading so they don't trigger a reload
        return info => { if (info && info.rev !== undefined) known = { rev: info.rev, fixRev: info.fixRev }; };
    };

    // Runs before i18n.js (same event, registered first) → the nav gets translated too
    if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", buildNav);
    else buildNav();
})();
