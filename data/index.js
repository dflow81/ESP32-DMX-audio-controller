let isDragging = false;
const baseEffects = [
    "static", "fade", "rainbow", "chase", "bounce",
    "dualwave", "pulse", "sparkle", "strobe",
    "fire", "candle", "aurora", "ocean", "sunset",
    "fullstrobe", "randomstrobe",
    "dimmerwave", "dimmerchase", "dimmerbounce",
    "disco","disco2", "lightorgan",
    "pump", "snareflash", "basswave"
];
let effects = baseEffects.slice();
// Display names where they differ from the internal name (custom chases are added)
const effectLabels = { lightorgan: "light organ", snareflash: "snare flash", basswave: "bass wave" };
const esc = t => String(t).replace(/[&<>"']/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));

// Add custom chases as effects "user1"…"user4"
function setUserChases(names) {
    effects = baseEffects.slice();
    (names || []).forEach((n, i) => {
        if (!n) return;
        effects.push("user" + (i + 1));
        effectLabels["user" + (i + 1)] = "★ " + n;
    });
    buildEffectButtons();
    setEffect(currentEffect || "static", false);
}
// Display name: every word capitalized ("light organ" → "Light Organ"); the internal name stays the same
const effectLabel = e => (effectLabels[e] || e).replace(/(^|\s)(\p{L})/gu, (m, sp, c) => sp + c.toUpperCase());

const canvas = document.getElementById('colorCanvas');
const ctx = canvas.getContext('2d');
const cursor = document.getElementById('colorCursor');
const radius = canvas.width / 2;

// Foldable sections: remember state per browser
function setupFolds() {
    document.querySelectorAll("details.fold").forEach(d => {
        try {
            const saved = localStorage.getItem("fold:" + d.id);
            if (saved !== null) d.open = saved === "1";
        } catch (e) {}
        d.addEventListener("toggle", () => {
            try { localStorage.setItem("fold:" + d.id, d.open ? "1" : "0"); } catch (e) {}
        });
    });
}

window.onload = () => {
    setupFolds();
    buildEffectButtons();
    setupStrobeButton();
    document.getElementById("tapBtn").addEventListener("pointerdown", e => { e.preventDefault(); tap(); });
    loadConfig();
    loadPresets();
    loadCues();
    setupHoldButton("fogBtn", "/api/fog", () => {
        if (fogConfigured) return true;
        alert("Noch keine Nebelmaschine eingerichtet.\nDen DMX-Kanal stellst du unter Lampen → Nebelmaschine ein.");
        return false;
    });
    drawCircle();
    connectLive();

    // Slider lock
    const sliders = document.querySelectorAll('input[type="range"]');
    sliders.forEach(s => {
        ["mousedown", "touchstart"].forEach(e => s.addEventListener(e, () => isDragging = true));
        ["mouseup", "touchend"].forEach(e => s.addEventListener(e, () => isDragging = false));
    });
};

function drawCircle() {
    for (let angle = 0; angle < 360; angle++) {
        const startAngle = (angle - 2) * Math.PI / 180;
        const endAngle = (angle) * Math.PI / 180;
        ctx.beginPath();
        ctx.moveTo(radius, radius);
        ctx.arc(radius, radius, radius, startAngle, endAngle);
        const grad = ctx.createRadialGradient(radius, radius, 0, radius, radius, radius);
        grad.addColorStop(0, 'white');
        grad.addColorStop(1, `hsl(${angle}, 100%, 50%)`);
        ctx.fillStyle = grad;
        ctx.fill();
    }
}

function loadConfig() {
    fetch("/api/getConfig").then(r => r.json()).then(data => {
        if (data.rev !== undefined) knownRev = data.rev;
        darkInfo.fixtures = (data.fixtures || []).length;
        darkInfo.schedStart = data.schedule ? data.schedule.start : "";
        if(!isDragging) {
            document.getElementById("master").value = data.master;
            document.getElementById("masterVal").textContent = data.master;
            if(data.timerSpeed) {
                document.getElementById("timerFader").value = data.timerSpeed;
                document.getElementById("timerVal").textContent = data.timerSpeed;
            }
            if(data.dropEnabled !== undefined) {
                document.getElementById("dropEnabled").checked = data.dropEnabled;
            }
            if(data.beatSync !== undefined) {
                document.getElementById("beatSync").checked = data.beatSync;
                document.getElementById("stepsPerBeat").value = String(data.stepsPerBeat);
                updateSyncUi();
            }
            if(data.dropAction !== undefined) {
                document.getElementById("dropAction").value = String(data.dropAction);
                dropPresetName = data.dropPreset || "";
                updateDropUi();
            }
            if(data.palette) showPalette(data.palette);
            if(data.fadeMs !== undefined) {
                document.getElementById("fadeMs").value = data.fadeMs;
                document.getElementById("fadeVal").textContent = fmtFade(data.fadeMs);
                document.getElementById("fxWidth").value = data.fxWidth;
                document.getElementById("widthVal").textContent = data.fxWidth;
                document.getElementById("fxIntensity").value = data.fxIntensity;
                document.getElementById("intensityVal").textContent = data.fxIntensity;
                document.getElementById("levelDim").checked = !!data.levelDim;
                document.getElementById("levelDimDepth").value = String(data.levelDimDepth);
            }
            buildStage(data);
            if (data.userChases) setUserChases(data.userChases);
            if (data.autoShowSmart !== undefined) document.getElementById("autoShowSmart").checked = data.autoShowSmart;
            if(data.groups) showGroups(data.groups, data.fixtures || []);
            if(data.fog) {
                const hasFog = data.fog.channel > 0;
                document.querySelectorAll(".fog-only").forEach(el => el.style.display = hasFog ? "" : "none");
                fogConfigured = hasFog;
                document.getElementById("fogBtn").classList.toggle("unconfigured", !hasFog);
                document.getElementById("fogOnDrop").checked = !!data.fog.onDrop;
            }
            if(data.standbyMin !== undefined) {
                document.getElementById("standbyMin").value = String(data.standbyMin);
                standbyPresetName = data.standbyPreset || "";
                document.getElementById("standbyPreset").value = standbyPresetName;
            }
            if(data.cueLoop !== undefined) document.getElementById("cueLoop").checked = data.cueLoop;
            document.getElementById("calHint").style.display = data.calibrated ? "" : "none";
            if(data.autoShow !== undefined) {
                document.getElementById("autoShow").checked = data.autoShow;
                document.getElementById("showBeats").value = String(data.showBeats);
            }
            if(data.audioThreshold !== undefined) {
                document.getElementById("threshold").value = data.audioThreshold;
                document.getElementById("thresholdVal").textContent = data.audioThreshold;
            }
        }
        setEffect(data.effect || "static", false);
    });
}

// --- Live status: via WebSocket (immediately on every beat), polling only as fallback ---
// A hidden tab (other app, screen off) closes the connection: it would only fill
// the controller's send queue. When it becomes visible again it reconnects at once.
let pollTimer = null, liveWs = null, reconnectTimer = null;
function connectLive() {
    clearTimeout(reconnectTimer);
    if (document.hidden || liveWs) return;
    const ws = new WebSocket(`ws://${location.host}/ws`);
    liveWs = ws;
    ws.onopen = () => {
        if (pollTimer) { clearInterval(pollTimer); pollTimer = null; }
    };
    ws.onmessage = e => showStatus(JSON.parse(e.data));
    ws.onclose = () => {
        if (liveWs === ws) liveWs = null;
        if (document.hidden) return;
        // Connection lost (e.g. restart): poll meanwhile and reconnect every 3 s
        if (!pollTimer) pollTimer = setInterval(updateStatus, 200);
        reconnectTimer = setTimeout(connectLive, 3000);
    };
}
document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
        clearTimeout(reconnectTimer);
        if (pollTimer) { clearInterval(pollTimer); pollTimer = null; }
        if (liveWs) { const ws = liveWs; liveWs = null; ws.close(); }
    } else {
        connectLive();
        updateStatus();   // show the current state right away
    }
});

let statusBusy = false;   // only one request at a time (weak Wi-Fi: don't pile up)
function updateStatus() {
    if (statusBusy) return;
    statusBusy = true;
    fetch("/api/status").then(r => r.json()).then(showStatus).catch(() => {}).finally(() => statusBusy = false);
}

// --- Changes from another device (other phone, MQTT, buttons): reload the lists ---
// The controller counts every change to presets, cues, groups, settings … ("rev").
let knownRev = null, revTimer = null;
function checkRev(rev) {
    if (rev === undefined || knownRev === null || rev === knownRev) return;
    clearTimeout(revTimer);
    revTimer = setTimeout(reloadAfterChange, 600);
}
function reloadAfterChange() {
    const a = document.activeElement;
    const typing = a && /^(INPUT|SELECT|TEXTAREA)$/.test(a.tagName) && a.type !== "range";
    if (isDragging || typing) { revTimer = setTimeout(reloadAfterChange, 1500); return; }
    loadConfig();   // sets knownRev
    loadPresets();
    if (!cuesDirty) loadCues();   // never discard unsaved cue edits
}

let shownPreset = -1;
function showStatus(data) {
    checkRev(data.rev);
    // Sync effect library and presets with the actual state
    if (data.effect !== undefined && data.effect !== currentEffect) setEffect(data.effect, false);
    if (data.preset !== undefined && data.preset !== shownPreset) {
        shownPreset = data.preset;
        markActivePreset();
    }
    const levelPercent = Math.min(100, data.level * 100); 
    meterIn(levelPercent, data.spec);
    if (data.beat) {
        const b = document.getElementById("beat");
        b.classList.add("on");
        setTimeout(() => b.classList.remove("on"), 150);
    }
    if (data.drop) {
        const d = document.getElementById("drop");
        d.classList.add("on");
        setTimeout(() => d.classList.remove("on"), 500);
    }
    document.getElementById("bpm").textContent = Math.round(data.bpm);
    if (!isDragging) document.getElementById("masterVal").textContent = data.master;
    if (data.energy !== undefined) document.getElementById("energyNow").textContent = ENERGY_NAMES[data.energy];
    if (data.sync !== undefined) {
        const sb = document.getElementById("syncBadge");
        let txt = "";
        if (data.sync === 1) txt = "Sync: Master – sendet an andere Controller";
        if (data.sync === 2) txt = data.syncRx ? "Sync: Slave – folgt dem Master" : "Sync: Slave – kein Master gefunden";
        sb.textContent = txt;
        sb.style.display = txt ? "" : "none";
    }
    showDarkReasons(data);
    if (data.standby !== undefined) {
        document.getElementById("standbyBadge").style.display = data.standby ? "" : "none";
    }
    if (data.fog !== undefined) document.getElementById("fogBtn").classList.toggle("on", data.fog);
    if (data.cueRunning !== undefined) showCueState(data.cueRunning, data.cueIndex);
    if (data.saveError !== undefined) document.getElementById("saveBadge").style.display = data.saveError ? "" : "none";
    if (data.loadWarning !== undefined) document.getElementById("loadBadge").style.display = data.loadWarning ? "" : "none";
    if (data.netActive !== undefined) {
        document.getElementById("netBadge").style.display = data.netActive ? "" : "none";
    }
    if (data.bpmLocked !== undefined) {
        document.getElementById("lockBtn").classList.toggle("on", data.bpmLocked);
    }
    if (data.blackout !== undefined) {
        document.getElementById("blackoutBtn").classList.toggle("on", data.blackout);
    }
}

// --- Tap tempo ---
function tap() {
    const btn = document.getElementById("tapBtn");
    btn.classList.add("on");
    setTimeout(() => btn.classList.remove("on"), 100);
    fetch("/api/tap").then(r => r.text()).then(bpm => {
        document.getElementById("bpm").textContent = bpm;
    });
}

function toggleBpmLock() {
    const on = !document.getElementById("lockBtn").classList.contains("on");
    document.getElementById("lockBtn").classList.toggle("on", on);
    api("/api/bpmLock?on=" + (on ? 1 : 0));
}

// --- Effects on beat ---
function updateSyncUi() {
    const sync = document.getElementById("beatSync").checked;
    document.getElementById("timerFader").disabled = sync;
    document.getElementById("stepsPerBeat").disabled = !sync;
}

function saveBeatSync() {
    updateSyncUi();
    const sync = document.getElementById("beatSync").checked ? 1 : 0;
    const div = document.getElementById("stepsPerBeat").value;
    api(`/api/settings?beatSync=${sync}&stepsPerBeat=${div}`);
}

// --- Drop reaction ---
let dropPresetName = "";
// Update all preset selectors (drop, standby, cue list)
let presetNames = [];
let standbyPresetName = "";
function fillPresetSelects(list) {
    presetNames = list.map(p => p.name);
    fillDropPresets(list);
    const sb = document.getElementById("standbyPreset");
    sb.innerHTML = "";
    sb.appendChild(new Option("nur dimmen (20 %)", ""));
    list.forEach(p => sb.appendChild(userOption(p.name)));
    sb.value = standbyPresetName;
    renderCues();
}

// <option> with a name the user typed (never translated)
function userOption(text, value = text) {
    const o = new Option(text, value);
    o.dataset.noi18n = "";
    return o;
}

function fillDropPresets(list) {
    const sel = document.getElementById("dropPreset");
    sel.innerHTML = "";
    list.forEach(p => sel.appendChild(userOption(p.name)));
    if (dropPresetName) sel.value = dropPresetName;
}

function updateDropUi() {
    const isPreset = document.getElementById("dropAction").value === "3";
    document.getElementById("dropPreset").style.display = isPreset ? "" : "none";
    if (dropPresetName) document.getElementById("dropPreset").value = dropPresetName;
}

function saveDropAction() {
    updateDropUi();
    const action = document.getElementById("dropAction").value;
    const preset = document.getElementById("dropPreset").value || "";
    if (action === "3" && !preset) alert("Zuerst ein Preset speichern, das beim Drop aufgerufen werden soll.");
    dropPresetName = preset;
    api(`/api/settings?dropAction=${action}&dropPreset=${encodeURIComponent(preset)}`);
}

// --- Auto show ---
function saveAutoShow() {
    const on = document.getElementById("autoShow").checked ? 1 : 0;
    const smart = document.getElementById("autoShowSmart").checked ? 1 : 0;
    const beats = document.getElementById("showBeats").value;
    api(`/api/settings?autoShow=${on}&showBeats=${beats}&autoShowSmart=${smart}`);
}

const ENERGY_NAMES = ["egal", "ruhig", "mittel", "wild"];

// --- Transition / effect parameters / volume ---
function fmtFade(ms) {
    ms = parseInt(ms);
    return ms === 0 ? "hart" : (ms / 1000).toLocaleString("de-DE", { maximumFractionDigits: 1 }) + " s";
}

// Each slider sends only its own value (otherwise a stale value of another slider
// would overwrite what someone changed on another device meanwhile)
function saveFx(id) {
    api(`/api/settings?${id}=${document.getElementById(id).value}`);
}

function saveLevelDim() {
    const on = document.getElementById("levelDim").checked ? 1 : 0;
    api(`/api/settings?levelDim=${on}&levelDimDepth=${document.getElementById("levelDimDepth").value}`);
}

function scheduleOverride() {
    api("/api/scheduleOverride?on=1");
}

// --- "Why is it dark?": prominent hint with the reason and a button to fix it ---
const darkInfo = { fixtures: -1, schedStart: "" };
function showDarkReasons(data) {
    const reasons = [];   // [text, button label, action, warning only]
    if (darkInfo.fixtures === 0)
        reasons.push(["Es sind noch keine Lampen angelegt.", "Lampen anlegen", () => location.href = "/dmxconfig"]);
    if (data.blackout)
        reasons.push(["Blackout ist an – alle Lampen sind dunkel.", "Blackout aus", toggleBlackout]);
    if (data.scheduleDark)
        reasons.push([darkInfo.schedStart ? `Zeitplan: Licht erst ab ${darkInfo.schedStart} Uhr.` : "Zeitplan: Licht ist gerade aus.",
                      "Jetzt einschalten", scheduleOverride]);
    if (data.master === 0)
        reasons.push(["Der Master-Regler steht auf 0.", "Master auf 100 %", () => setMasterTo(255)]);
    else if (data.master !== undefined && data.master < 26)
        reasons.push([`Der Master-Regler steht nur auf ${Math.round(data.master / 2.55)} %.`, "Master auf 100 %", () => setMasterTo(255), true]);

    const box = document.getElementById("darkBanner");
    const key = reasons.map(r => r[0]).join("|");
    if (box.dataset.key === key) return;          // unchanged → don't rebuild (keeps buttons clickable)
    box.dataset.key = key;
    box.replaceChildren(...reasons.map(([text, label, action, warn]) => {
        const row = document.createElement("div");
        row.className = "dark-row" + (warn ? " warn" : "");
        const span = document.createElement("span");
        span.textContent = (warn ? "Hinweis: " : "Darum ist es dunkel: ") + text;
        const btn = document.createElement("button");
        btn.textContent = label;
        btn.onclick = action;
        row.append(span, btn);
        return row;
    }));
    box.style.display = reasons.length ? "" : "none";
}

function setMasterTo(v) {
    document.getElementById("master").value = v;
    document.getElementById("masterVal").textContent = v;
    saveMaster(v);
}

// --- Virtual stage: compute colors from the sent DMX values ---
let stageItems = [];
function buildStage(cfg) {
    const box = document.getElementById("stage");
    box.innerHTML = "";
    stageItems = [];
    (cfg.fixtures || []).forEach((fx, index) => {
        const def = (cfg.fixtureTypes || {})[fx.type];
        if (!def) return;
        const el = document.createElement("div");
        el.className = "stage-fx";
        const lamp = document.createElement("div");
        lamp.className = "stage-lamp";
        const dot = document.createElement("div");
        dot.className = "stage-dot";
        if (def.offsetPan >= 0) lamp.appendChild(dot);
        const name = document.createElement("div");
        name.className = "stage-name";
        name.dataset.noi18n = "";
        name.textContent = fx.name;
        el.append(lamp, name);
        box.appendChild(el);
        el.title = "Tippen: Lampe blinkt 5 s";
        el.onclick = () => fetch("/api/identify?id=" + index);
        stageItems.push({ base: fx.start - 1, def, lamp, dot });
    });
    if (!stageItems.length) box.innerHTML = "<div class='preset-hint'>Noch keine Lampen angelegt (Seite Lampen).</div>";
}

function drawStage(data) {
    const val = (base, off) => (off >= 0 && base + off < data.length) ? data[base + off] : -1;
    stageItems.forEach(it => {
        const d = it.def;
        let dim = val(it.base, d.offsetDimmer); dim = dim < 0 ? 1 : dim / 255;
        let r = Math.max(0, val(it.base, d.offsetR)), g = Math.max(0, val(it.base, d.offsetG));
        let b = Math.max(0, val(it.base, d.offsetB)), w = Math.max(0, val(it.base, d.offsetW));
        r = Math.min(255, (r + w) * dim); g = Math.min(255, (g + w) * dim); b = Math.min(255, (b + w) * dim);
        const col = `rgb(${r | 0},${g | 0},${b | 0})`;
        it.lamp.style.background = col;
        it.lamp.style.boxShadow = (r + g + b > 30) ? `0 0 18px ${col}` : "none";
        if (d.offsetPan >= 0) {
            const pan = val(it.base, d.offsetPan), tilt = val(it.base, d.offsetTilt);
            it.dot.style.left = (Math.max(0, pan) / 255 * 100) + "%";
            it.dot.style.top = (Math.max(0, tilt) / 255 * 100) + "%";
        }
    });
}

let dmxBusy = false;   // only one request at a time (weak Wi-Fi: don't pile up)
setInterval(() => {
    if (dmxBusy || document.hidden || !document.getElementById("stageCard").open || !stageItems.length) return;
    dmxBusy = true;
    fetch("/api/dmx", { cache: "no-store" }).then(r => r.arrayBuffer())
        .then(buf => drawStage(new Uint8Array(buf))).catch(() => {}).finally(() => dmxBusy = false);
}, 150);

// --- Spectrum ---
// --- Level + spectrum: animated in the browser's own rhythm ---
// The live data arrive about 10×/s – over a weak Wi-Fi in bursts with gaps of
// seconds. So the display doesn't jump to each value but glides there, and sinks
// slowly when nothing comes instead of freezing.
const meter = { level: 0, spec: new Array(16).fill(0), tLevel: 0, tSpec: new Array(16).fill(0),
                lastMs: 0, stallMs: -1e9 };
function meterIn(level, spec) {
    const now = performance.now();
    if (meter.lastMs && now - meter.lastMs > 1200) meter.stallMs = now;   // gap in the data stream
    meter.lastMs = now;
    meter.tLevel = level;
    if (spec) meter.tSpec = spec;
}
function meterFrame() {
    const now = performance.now();
    const stale = now - meter.lastMs > 250;
    const follow = (cur, target) => {
        if (stale) target = 0;                        // no data: sink slowly
        return cur + (target - cur) * (target > cur ? 0.45 : stale ? 0.04 : 0.2);
    };
    meter.level = follow(meter.level, meter.tLevel);
    document.getElementById("levelBar").style.width = meter.level.toFixed(1) + "%";

    const c = document.getElementById("specCanvas");
    if (c.width !== c.clientWidth) c.width = c.clientWidth;
    const g = c.getContext("2d");
    const n = meter.tSpec.length, w = c.width / n;
    if (meter.spec.length !== n) meter.spec = new Array(n).fill(0);
    g.clearRect(0, 0, c.width, c.height);
    for (let i = 0; i < n; i++) {
        meter.spec[i] = follow(meter.spec[i], meter.tSpec[i]);
        const h = meter.spec[i] / 255 * c.height;
        g.fillStyle = `hsl(${(i / n) * 270}, 90%, 55%)`;   // bass red … highs violet
        g.fillRect(i * w + 1, c.height - h, w - 2, h);
    }

    // Hint while the connection keeps stalling (gap within the last 15 s)
    document.getElementById("linkHint").style.display = now - meter.stallMs < 15000 ? "" : "none";
    requestAnimationFrame(meterFrame);
}
requestAnimationFrame(meterFrame);

// --- Hold buttons (fog): send "on" every 250 ms while pressed ---
let fogConfigured = false;
// canStart (optional): asked before starting; false = send nothing
function setupHoldButton(id, url, canStart) {
    const btn = document.getElementById(id);
    let timer = null;
    const start = e => {
        e.preventDefault();
        if (timer) return;
        if (canStart && !canStart()) return;
        btn.classList.add("on");
        fetch(url + "?on=1");
        timer = setInterval(() => fetch(url + "?on=1"), 250);
    };
    const stop = () => {
        if (!timer) return;
        clearInterval(timer);
        timer = null;
        btn.classList.remove("on");
        fetch(url + "?on=0");
    };
    btn.addEventListener("pointerdown", start);
    ["pointerup", "pointerleave", "pointercancel"].forEach(ev => btn.addEventListener(ev, stop));
    btn.addEventListener("contextmenu", e => e.preventDefault());
    window.addEventListener("blur", stop);
}

function saveFogOnDrop() {
    api("/api/settings?fogOnDrop=" + (document.getElementById("fogOnDrop").checked ? 1 : 0));
}

// --- Microphone calibration ---
let calTimer = null;
function toggleCal() {
    const p = document.getElementById("calPanel");
    p.style.display = p.style.display === "none" ? "" : "none";
    if (p.style.display === "") calPoll();
}

function calShow(st) {
    document.getElementById("calSil").textContent = st.silence ? "✓" : "";
    document.getElementById("calMus").textContent = st.music ? "✓" : "";
    document.getElementById("calFill").style.width = (st.phase ? st.progress : 0) + "%";
    if (st.message) document.getElementById("calMsg").textContent = st.message;
}

let calMeasuring = false;   // a measurement is running (don't check the displayed text – it may be translated)
function calPoll() {
    fetch("/api/calibrate").then(r => r.json()).then(st => {
        calShow(st);
        clearTimeout(calTimer);
        if (st.phase) calTimer = setTimeout(calPoll, 300);
        else if (calMeasuring) {
            calMeasuring = false;
            document.getElementById("calMsg").textContent = "Messung fertig.";
        }
    });
}

function calStep(step) {
    if (step === "silence" || step === "music") {
        calMeasuring = true;
        document.getElementById("calMsg").textContent = "Messe … bitte warten";
    }
    fetch("/api/calibrate?step=" + step).then(r => r.json()).then(st => {
        calShow(st);
        if (step === "apply" && st.ok) loadConfig(); // slider is now at 100
        if (st.phase) calPoll();
    });
}

// --- Color palette ---
const PALETTE_MAX = 8;
function showPalette(p) {
    document.getElementById("paletteOn").checked = !!p.on;
    document.getElementById("paletteSize").value = String(p.size);
    (p.colors || []).forEach((c, i) => { const el = document.getElementById("pal" + i); if (el) el.value = c; });
    updatePaletteUi();
}

function updatePaletteUi() {
    const n = parseInt(document.getElementById("paletteSize").value);
    for (let i = 0; i < PALETTE_MAX; i++) document.getElementById("pal" + i).style.display = i < n ? "" : "none";
}

function savePalette() {
    updatePaletteUi();
    const on = document.getElementById("paletteOn").checked ? 1 : 0;
    const n = document.getElementById("paletteSize").value;
    const cols = [...Array(PALETTE_MAX).keys()].map(i => document.getElementById("pal" + i).value).join(",");
    api(`/api/settings?paletteOn=${on}&paletteSize=${n}&palette=${encodeURIComponent(cols)}`);
}

// --- Groups ---
function showGroups(groups, fixtures) {
    const rows = document.getElementById("groupRows");
    rows.innerHTML = "";
    let any = false;
    groups.forEach((g, i) => {
        const nr = i + 1;
        const count = fixtures.filter(f => f.group === nr).length;
        if (count === 0) return;
        any = true;
        const send = params => api(`/api/setGroup?g=${nr}&` + params);

        const row = document.createElement("div");
        row.className = "group-row";

        const name = document.createElement("input");
        name.type = "text"; name.maxLength = 20;
        name.placeholder = "Gruppe " + nr;
        name.value = g.name || "";
        name.onchange = () => send("name=" + encodeURIComponent(name.value));

        const info = document.createElement("span");
        info.className = "preset-hint";
        info.textContent = count + (count === 1 ? " Lampe" : " Lampen");

        const customLbl = document.createElement("label");
        const custom = document.createElement("input");
        custom.type = "checkbox"; custom.checked = !!g.custom;
        customLbl.append(custom, " eigener Effekt");

        const eff = document.createElement("select");
        ["none"].concat(effects).forEach(e => eff.appendChild(new Option(e === "none" ? "aus" : effectLabel(e), e)));
        eff.value = g.effect || "static";

        const col = document.createElement("input");
        col.type = "color"; col.value = g.color || "#ff0000";

        const update = () => { eff.disabled = col.disabled = !custom.checked; };
        custom.onchange = () => { update(); send("custom=" + (custom.checked ? 1 : 0)); };
        eff.onchange = () => send("effect=" + encodeURIComponent(eff.value));
        col.onchange = () => send("color=" + encodeURIComponent(col.value));
        update();

        row.append(name, info, customLbl, eff, col);
        rows.appendChild(row);
    });
    document.getElementById("groupsCard").style.display = any ? "" : "none";
}

// --- Standby ---
function saveStandby() {
    const min = document.getElementById("standbyMin").value;
    standbyPresetName = document.getElementById("standbyPreset").value;
    api(`/api/settings?standbyMin=${min}&standbyPreset=${encodeURIComponent(standbyPresetName)}`);
}

// --- Cue list ---
let cues = [];
let cueRunning = false, cueIndex = -1;
let cuesDirty = false;   // edited here but not saved yet

function loadCues() {
    fetch("/api/cues").then(r => r.json()).then(data => {
        cues = data.cues || [];
        cuesDirty = false;
        document.getElementById("cueLoop").checked = !!data.loop;
        renderCues();
        showCueState(data.running, data.index);
    });
}

function renderCues() {
    const box = document.getElementById("cueRows");
    if (!box) return;
    box.innerHTML = "";
    if (cues.length === 0) {
        box.innerHTML = "<div class='preset-hint'>Noch keine Cues. Erst Presets speichern, dann hier mit „+ Cue“ hinzufügen.</div>";
        return;
    }
    cues.forEach((c, i) => {
        const row = document.createElement("div");
        row.className = "cue-row" + (cueRunning && i === cueIndex ? " active" : "");

        const nr = document.createElement("span");
        nr.className = "cue-nr";
        nr.textContent = i + 1;

        const sel = document.createElement("select");
        presetNames.forEach(n => sel.appendChild(userOption(n)));
        if (c.preset && !presetNames.includes(c.preset)) sel.appendChild(new Option(c.preset + " (fehlt)", c.preset));
        sel.value = c.preset;
        sel.onchange = () => { c.preset = sel.value; cuesDirty = true; };

        const dur = document.createElement("input");
        dur.type = "number"; dur.min = 1; dur.max = 9999; dur.value = c.dur;
        dur.onchange = () => { c.dur = Math.max(1, parseInt(dur.value) || 1); cuesDirty = true; };

        const unit = document.createElement("select");
        unit.appendChild(new Option("Beats", "1"));
        unit.appendChild(new Option("Sek.", "0"));
        unit.value = c.beats ? "1" : "0";
        unit.onchange = () => { c.beats = unit.value === "1"; cuesDirty = true; };

        const del = document.createElement("button");
        del.className = "preset-del";
        del.textContent = "✕";
        del.title = "Cue entfernen";
        del.setAttribute("aria-label", "Cue entfernen");
        del.onclick = () => { cues.splice(i, 1); cuesDirty = true; renderCues(); };

        row.append(nr, sel, dur, unit, del);
        box.appendChild(row);
    });
}

function addCue() {
    if (presetNames.length === 0) return alert("Bitte zuerst Presets speichern.");
    if (cues.length >= 32) return alert("Maximal 32 Cues.");
    cues.push({ preset: presetNames[0], dur: 16, beats: true });
    cuesDirty = true;
    renderCues();
}

function saveCues() {
    api("/api/saveCues", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(cues)
    }, "Fehler beim Speichern.").then(r => {
        if (!r) return;
        cuesDirty = false;
        toast("Cue-Liste gespeichert.");
    });
}

function saveCueLoop() {
    api("/api/settings?cueLoop=" + (document.getElementById("cueLoop").checked ? 1 : 0));
}

function cueAction(action) {
    if (action === "start" && cues.length === 0) return alert("Die Cue-Liste ist leer.");
    api("/api/cue?action=" + action).then(r => {
        if (r && action === "start") document.getElementById("autoShow").checked = false;
    });
}

function showCueState(running, index) {
    if (running === cueRunning && index === cueIndex) return;
    cueRunning = running; cueIndex = index;
    const txt = running ? `läuft – Cue ${index + 1} von ${cues.length}` : "";
    document.getElementById("cueState").textContent = txt;
    document.getElementById("cueStateHead").textContent = txt;   // also visible when the section is collapsed
    // Only move the highlight – rebuilding the rows would close a list someone is just choosing in
    document.querySelectorAll("#cueRows .cue-row").forEach((row, i) =>
        row.classList.toggle("active", running && i === index));
}

// --- Blackout ---
function toggleBlackout() {
    const on = !document.getElementById("blackoutBtn").classList.contains("on");
    document.getElementById("blackoutBtn").classList.toggle("on", on);
    api("/api/blackout?on=" + (on ? 1 : 0));
}

// --- Presets ---
function loadPresets() {
    fetch("/api/presets").then(r => r.json()).then(list => {
        fillPresetSelects(list);
        const box = document.getElementById("presetButtons");
        box.innerHTML = "";
        if (list.length === 0) {
            box.innerHTML = "<div class='preset-hint'>Noch keine Presets gespeichert.</div>";
            return;
        }
        list.forEach(p => {
            const item = document.createElement("div");
            item.className = "preset-item";

            const btn = document.createElement("button");
            btn.className = "preset-btn";
            btn.dataset.id = p.id;
            btn.style.borderLeftColor = p.color;
            const nm = document.createElement("span");
            nm.className = "pn";
            nm.textContent = p.name;
            nm.dataset.noi18n = "";
            const sub = document.createElement("span");
            sub.className = "ps";
            sub.textContent = `${effectLabel(p.effect)} · ${Math.round(p.master * 100 / 255)} %`;
            btn.append(nm, sub);
            btn.title = `${p.effect}, Speed ${p.speed} ms, Master ${p.master}`;
            btn.onclick = () => loadPreset(p.id, p.name);

            const del = document.createElement("button");
            del.className = "preset-del";
            del.textContent = "✕";
            del.title = "Löschen";
            del.setAttribute("aria-label", "Preset löschen");
            del.onclick = () => deletePreset(p.id, p.name);

            const en = document.createElement("button");
            en.className = "preset-energy e" + (p.energy || 0);
            en.textContent = p.energy ? "⚡" + ["", "1", "2", "3"][p.energy] : "⚡";
            en.title = "Energie: " + ENERGY_NAMES[p.energy || 0] + " (tippen zum Ändern)";
            en.setAttribute("aria-label", en.title);
            en.onclick = () => api(`/api/presetEnergy?id=${p.id}&name=${encodeURIComponent(p.name)}&e=${((p.energy || 0) + 1) % 4}`)
                .then(loadPresets);

            item.append(btn, en, del);
            box.appendChild(item);
        });
        markActivePreset();
    });
}

// Delete and energy only in edit mode (fewer mistaps on the phone)
function togglePresetEdit() {
    const on = document.getElementById("presetButtons").classList.toggle("editing");
    document.querySelectorAll(".edit-only").forEach(el => el.classList.toggle("show", on));
    const b = document.getElementById("presetEditBtn");
    b.textContent = on ? "Fertig" : "Bearbeiten";
    b.setAttribute("aria-pressed", on ? "true" : "false");
}

function markActivePreset() {
    document.querySelectorAll(".preset-btn").forEach(b =>
        b.classList.toggle("active", parseInt(b.dataset.id) === shownPreset));
}

// The name goes along: if the list changed on another device meanwhile, the controller
// refuses (409) instead of recalling/deleting a different preset
function loadPreset(id, name) {
    api(`/api/loadPreset?id=${id}&name=${encodeURIComponent(name)}`).then(r => r ? loadConfig() : loadPresets());
}

function savePreset() {
    const input = document.getElementById("presetName");
    const name = input.value.trim();
    if (!name) return alert("Bitte einen Namen eingeben.");
    fetch("/api/savePreset?name=" + encodeURIComponent(name)).then(async r => {
        if (!r.ok) return alert(await r.text());
        input.value = "";
        loadPresets();
    }).catch(() => toast("Keine Verbindung zum Controller.", true));
}

function deletePreset(id, name) {
    if (!confirm(`Preset "${name}" löschen?`)) return;
    api(`/api/deletePreset?id=${id}&name=${encodeURIComponent(name)}`).then(() => loadPresets());
}

function previewMaster(v) { document.getElementById("masterVal").textContent = v; }
function saveMaster(v) { api("/api/setMaster?value=" + v); }
function previewThreshold(v) { document.getElementById("thresholdVal").textContent = v; }
function saveThreshold(v) { api("/api/setThreshold?value=" + v); }
// Strobe button: while pressed send "on" every 250 ms (the ESP stops after 600 ms without signal)
let strobeTimer = null;
function strobeStart(e) {
    e.preventDefault();
    if (strobeTimer) return;
    document.getElementById("strobeBtn").classList.add("on");
    fetch("/api/strobe?on=1");
    strobeTimer = setInterval(() => fetch("/api/strobe?on=1"), 250);
}
function strobeStop() {
    if (!strobeTimer) return;
    clearInterval(strobeTimer);
    strobeTimer = null;
    document.getElementById("strobeBtn").classList.remove("on");
    fetch("/api/strobe?on=0");
}
function setupStrobeButton() {
    const btn = document.getElementById("strobeBtn");
    btn.addEventListener("pointerdown", strobeStart);
    ["pointerup", "pointerleave", "pointercancel"].forEach(ev => btn.addEventListener(ev, strobeStop));
    btn.addEventListener("contextmenu", e => e.preventDefault()); // no long-press menu on phones
    window.addEventListener("blur", strobeStop);
}

function saveDrop(on) { api("/api/setDrop?on=" + (on ? 1 : 0)); }

// Sends at most every `ms` while something is moved, and always the last value
// (otherwise every slider/wheel step is one request – too much for the ESP)
function throttle(fn, ms) {
    let last = 0, timer = null, args = null;
    return (...a) => {
        args = a;
        const wait = last + ms - Date.now();
        if (wait <= 0) { clearTimeout(timer); timer = null; last = Date.now(); fn(...args); }
        else if (!timer) timer = setTimeout(() => { timer = null; last = Date.now(); fn(...args); }, wait);
    };
}

const sendTimer = throttle(t => fetch("/api/setTimer?ms=" + t).catch(() => {}), 100);
function setTimer() {
    const t = document.getElementById("timerFader").value;
    document.getElementById("timerVal").textContent = t;
    sendTimer(t);
}

// Effect library grouped by kind; custom chases get their own group
const EFFECT_GROUPS = [
    ["Farbe & Stimmung", ["static", "fade", "rainbow", "dualwave", "pulse", "aurora", "ocean", "sunset", "fire", "candle"]],
    ["Lauflicht", ["chase", "bounce"]],
    ["Musik", ["disco", "disco2", "lightorgan", "pump", "snareflash", "basswave"]],
    ["Strobe & Weiß", ["strobe", "fullstrobe", "randomstrobe", "sparkle", "dimmerwave", "dimmerchase", "dimmerbounce"]],
];

// Short description per effect (tooltip; long press on phones)
const EFFECT_INFO = {
    static: "Alle Lampen in der Grundfarbe.",
    fade: "Alle Lampen wechseln gemeinsam langsam durch alle Farben.",
    rainbow: "Regenbogen, der über die Lampen wandert.",
    dualwave: "Welle zwischen zwei Farben (Rot/Grün oder Palettenfarbe 1 und 2).",
    pulse: "Alle Lampen pulsieren gemeinsam (Rot oder Palettenfarben).",
    aurora: "Polarlicht: Blau-Grün-Welle über die Lampen.",
    ocean: "Meer: Blau-Türkis-Welle über die Lampen.",
    sunset: "Sonnenuntergang: warmes Rot-Orange, langsam schwankend.",
    fire: "Feuer: flackerndes Rot-Orange, jede Lampe für sich.",
    candle: "Kerzenlicht: ruhiges warmes Flackern.",
    chase: "Ein Licht läuft von Lampe zu Lampe (Rot oder Palettenfarben).",
    bounce: "Ein Licht läuft hin und her (Rot oder Palettenfarben).",
    disco: "Alle Lampen wechseln im Takt gemeinsam auf eine zufällige Farbe.",
    disco2: "Jede Lampe wechselt im Takt auf eine eigene kräftige Farbe.",
    lightorgan: "Lichtorgel: Bass rot, Mitten grün, Höhen blau – je Lampe ein Band.",
    pump: "Alle Lampen leuchten bei jedem Kick hell auf und klingen ab.",
    snareflash: "Grundfarbe gedimmt, bei jeder Snare ein weißer Blitz.",
    basswave: "Die Bass-Lautstärke läuft als Welle von der ersten zur letzten Lampe.",
    strobe: "Weißer Stroboskop-Blitz im Effekt-Tempo.",
    fullstrobe: "Kurzer, harter weißer Blitz im Effekt-Tempo.",
    randomstrobe: "Weiße Blitze zufällig verteilt auf die Lampen.",
    sparkle: "Funkeln: einzelne Lampen blitzen weiß auf und verglimmen.",
    dimmerwave: "Weiße Helligkeitswelle über die Lampen.",
    dimmerchase: "Weißes Lauflicht von Lampe zu Lampe.",
    dimmerbounce: "Weißes Lauflicht hin und her.",
};

function buildEffectButtons() {
    const container = document.getElementById("effectButtons");
    const info = e => EFFECT_INFO[e] ? ` title="${esc(EFFECT_INFO[e])}"` : (e.startsWith("user") ? ` title="${esc(t("Eigenes Lauflicht (Seite Lauflicht)"))}"` : "");
    const btn = e => `<button id="btn-${e}" class="effect-btn"${e.startsWith("user") ? " data-noi18n" : ""}${info(e)} onclick="effectClick(event, '${e}')">${esc(effectLabel(e))}</button>`;
    const groups = EFFECT_GROUPS.map(([title, list]) => [title, list.filter(e => effects.includes(e))]);
    const listed = groups.flatMap(g => g[1]);
    const own = effects.filter(e => !listed.includes(e));   // custom chases user1…user4
    if (own.length) groups.push(["Eigene Lauflichter", own]);
    container.innerHTML = groups.filter(g => g[1].length).map(([title, list]) =>
        `<div class="fx-cat">${esc(title)}</div><div class="fx-grid">${list.map(btn).join("")}</div>`
    ).join("");
    setupEffectLongPress(container);
}

// Long press (phones have no tooltips): show the description instead of switching the effect
let effectLongPressed = false;
function setupEffectLongPress(container) {
    if (container.dataset.lp) return;
    container.dataset.lp = "1";
    let timer = null;
    const cancel = () => { clearTimeout(timer); timer = null; };
    container.addEventListener("pointerdown", e => {
        const b = e.target.closest(".effect-btn");
        effectLongPressed = false;
        if (!b || !b.title) return;
        timer = setTimeout(() => { effectLongPressed = true; toast(b.title); }, 500);
    });
    ["pointerup", "pointerleave", "pointercancel", "pointermove"].forEach(ev =>
        container.addEventListener(ev, e => { if (ev !== "pointermove" || Math.abs(e.movementX) + Math.abs(e.movementY) > 6) cancel(); }));
    container.addEventListener("contextmenu", e => { if (e.target.closest(".effect-btn")) e.preventDefault(); });
}
function effectClick(e, name) {
    if (effectLongPressed) { effectLongPressed = false; return; }
    setEffect(name);
}

let currentEffect = "";
function setEffect(name, sendRequest = true) {
    currentEffect = name;
    if(sendRequest) api("/api/setEffect?name=" + encodeURIComponent(name));
    document.getElementById("activeEffect").textContent = effectLabel(name);
    document.getElementById("dockEffect").textContent = effectLabel(name);
    
    // Reset all buttons
    document.querySelectorAll(".effect-btn").forEach(btn => btn.classList.remove("active"));
    
    // Activate only the one button
    const activeBtn = document.getElementById("btn-" + name);
    if (activeBtn) activeBtn.classList.add("active");
}


function pickColor(e) {
    const rect = canvas.getBoundingClientRect();
    const pt = e.touches ? e.touches[0] : e;
    // Displayed size may differ from the canvas size → scale; outside the circle
    // (corners, finger slipped off) take the edge instead of transparent = black
    const sx = canvas.width / rect.width, sy = canvas.height / rect.height;
    let x = (pt.clientX - rect.left) * sx, y = (pt.clientY - rect.top) * sy;
    const dx = x - radius, dy = y - radius, d = Math.hypot(dx, dy), max = radius - 2;
    if (d > max) { x = radius + dx / d * max; y = radius + dy / d * max; }
    const imgData = ctx.getImageData(Math.round(x), Math.round(y), 1, 1).data;
    const hex = "#" + ((1 << 24) + (imgData[0] << 16) + (imgData[1] << 8) + imgData[2]).toString(16).slice(1);

    cursor.style.left = (x / sx) + 'px';
    cursor.style.top = (y / sy) + 'px';
    cursor.style.opacity = "1";
    sendQuickColor(hex);
}

// The controller switches to "static" itself → only update the display here
const sendColor = throttle(hex => fetch("/api/setColor?hex=" + encodeURIComponent(hex)).catch(() => {}), 80);
function sendQuickColor(hex) {
    sendColor(hex);
    setEffect('static', false);
}

canvas.addEventListener('mousedown', (e) => { isDragging = true; pickColor(e); });
window.addEventListener('mouseup', () => isDragging = false);
canvas.addEventListener('mousemove', (e) => { if(isDragging) pickColor(e); });
canvas.addEventListener('touchstart', (e) => { isDragging = true; pickColor(e); }, {passive:false});
canvas.addEventListener('touchmove', (e) => { if(isDragging) pickColor(e); e.preventDefault(); }, {passive:false});
canvas.addEventListener('touchend', () => isDragging = false);
