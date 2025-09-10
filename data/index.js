// Elements
const openBtn = document.getElementById("openModalBtn");
const overlay = document.getElementById("modalOverlay");
const modal = document.getElementById("modal");
const listEl = document.getElementById("list");
const filterEl = document.getElementById("filter");
const refreshBtn = document.getElementById("refreshBtn");
const scanState = document.getElementById("scanState");
const footText = document.getElementById("footText");
const footSpin = document.getElementById("footSpinner");
const statusEl = document.getElementById("status");

// Selected details
const selSsid = document.getElementById("selSsid");
const selSec = document.getElementById("selSec");
const selCh = document.getElementById("selCh");
const selRssi = document.getElementById("selRssi");
const bars = Array.from(document.querySelectorAll("#signalBars .bar"));
const pwInput = document.getElementById("password");

const dot = document.getElementById("netDot");
const text = document.getElementById("netText");
const ipEl = document.getElementById("netIP");
const rsEl = document.getElementById("netRSSI");

function setBadge(status) {
  let color = "#9ca3af",
    label = status;
  switch (status) {
    case "ONLINE":
      color = "#16a34a";
      label = "Online";
      break;
    case "WIFI_ONLY":
      color = "#f59e0b";
      label = "Wi-Fi only";
      break;
    case "CAPTIVE_PORTAL":
      color = "#06b6d4";
      label = "Captive portal";
      break;
    case "DISCONNECTED":
      color = "#ef4444";
      label = "Offline";
      break;
  }
  dot.style.background = color;
  text.textContent = label;
}

let networks = [];
let pollTimer = null;
let selectedIndex = -1;

// Modal controls
function openModal() {
  overlay.style.display = "block";
  modal.style.display = "grid";
  scanState.textContent = "Starting…";
  footText.textContent = "Scanning for networks…";
  footSpin.style.display = "inline-block";
  startScan(); // kick off immediately
  filterEl.value = "";
  filterEl.focus({ preventScroll: true });
  trapFocus(true);
}
function closeModal() {
  overlay.style.display = "none";
  modal.style.display = "none";
  clearInterval(pollTimer);
  pollTimer = null;
  trapFocus(false);
}

document.getElementById("closeBtn").onclick = closeModal;
document.getElementById("closeBtn2").onclick = closeModal;
overlay.onclick = closeModal;
window.addEventListener("keydown", (e) => {
  if (e.key === "Escape") closeModal();
});

openBtn.addEventListener("click", openModal);
refreshBtn.addEventListener("click", () => {
  startScan(true);
});
filterEl.addEventListener("input", () => renderList());

// Focus trap (minimal)
function trapFocus(enable) {
  if (!enable) {
    modal.tabIndex = -1;
    return;
  }
  const focusables = modal.querySelectorAll(
    'button, [href], input, select, textarea, [tabindex]:not([tabindex="-1"])'
  );
  const first = focusables[0],
    last = focusables[focusables.length - 1];
  modal.addEventListener(
    "keydown",
    (e) => {
      if (e.key !== "Tab") return;
      if (e.shiftKey && document.activeElement === first) {
        last.focus();
        e.preventDefault();
      } else if (!e.shiftKey && document.activeElement === last) {
        first.focus();
        e.preventDefault();
      }
    },
    { once: true }
  );
}

// assuming you already have: networks[], selectedIndex, pwInput, footText, footSpin, etc.

async function postJSON(url, data) {
  return fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(data),
  });
}

let connectPoll = null;

async function connectSelected() {
  const n = networks[selectedIndex];
  if (!n) return alert("Select a network first.");
  if (n.secure !== "OPEN" && !pwInput.value) return alert("Enter password.");

  footText.textContent = `Connecting to "${n.ssid}"…`;
  footSpin.style.display = "inline-block";

  try {
    const res = await postJSON("/wifi/connect", {
      ssid: n.ssid,
      password: pwInput.value || "",
    });
    const data = await res.json();
    if (!data.ok) {
      footText.textContent = `Failed to start connect: ${
        data.error || "unknown"
      }`;
      footSpin.style.display = "none";
      return;
    }

    // alert(`Connected successfully`);
  } catch (e) {
    footText.textContent = "Network error starting connection.";
    footSpin.style.display = "none";
    return;
  }

  if (connectPoll) clearInterval(connectPoll);
  connectPoll = setInterval(checkConnectStatus, 1000);
}

async function checkConnectStatus() {
  try {
    const r = await fetch("/wifi/status");
    const s = await r.json();

    if (s.state === "connecting" || s.state === "idle") {
      footText.textContent = `Connecting… (${s.result})`;
      return;
    }

    clearInterval(connectPoll);
    connectPoll = null;

    if (s.state === "connected") {
      footText.textContent = `Connected to ${s.ssid} (IP ${s.ip}) 🎉`;
      footSpin.style.display = "none";
      // Optionally auto-close the modal or update a “Current network” badge on the page.
    } else if (s.state === "failed") {
      footText.textContent = `Connection failed: ${s.result}${
        s.reason ? " (" + s.reason + ")" : ""
      }`;
      footSpin.style.display = "none";
      // You can shake the password input, etc.
    }
  } catch (e) {
    clearInterval(connectPoll);
    connectPoll = null;
    footText.textContent = "Status check error.";
    footSpin.style.display = "none";
  }
}

// Scan logic
async function startScan(isRefresh = false) {
  try {
    await fetch("/scan/start");
  } catch {
    scanState.textContent = "Failed to start";
    footText.textContent = "Failed to start scan.";
    footSpin.style.display = "none";
    return;
  }
  if (!isRefresh) listEl.innerHTML = "";
  if (pollTimer) clearInterval(pollTimer);
  pollTimer = setInterval(checkResults, 800);
  scanState.textContent = "Scanning…";
  footText.textContent = "Scanning…";
  statusEl.textContent = "Scanning…";
  footSpin.style.display = "inline-block";
}

async function checkResults() {
  try {
    const r = await fetch("/scan/results");
    const d = await r.json();
    if (d.status === "scanning" || d.status === "idle") {
      scanState.textContent = "Scanning…";
      return;
    }
    console.log(r, d);
    if (d.status === "done") {
      clearInterval(pollTimer);
      pollTimer = null;
      networks = (d.networks || []).sort((a, b) => b.rssi - a.rssi);
      renderList();
      scanState.textContent = `Found ${networks.length}`;
      footText.textContent = `Found ${networks.length} network(s).`;
      statusEl.textContent = `Found ${networks.length} network(s)`;
      footSpin.style.display = "none";
    }
  } catch {
    clearInterval(pollTimer);
    pollTimer = null;
    scanState.textContent = "Error";
    footText.textContent = "Scan error.";
    footSpin.style.display = "none";
  }
}

// Rendering
function renderList() {
  const q = filterEl.value.toLowerCase().trim();
  const view = q
    ? networks.filter((n) => (n.ssid || "").toLowerCase().includes(q))
    : networks;

  listEl.innerHTML = "";
  if (!view.length) {
    const empty = document.createElement("div");
    empty.className = "row";
    empty.innerHTML = '<span class="muted">No networks found.</span>';
    listEl.appendChild(empty);
    setSelected(-1);
    return;
  }

  view.forEach((n, idx) => {
    const row = document.createElement("div");
    row.className = "row";
    row.tabIndex = 0;
    row.onclick = () => {
      // Map index in filtered view back to full list index
      const realIndex = networks.indexOf(n);
      setSelected(realIndex);
    };
    row.onkeydown = (e) => {
      if (e.key === "Enter") row.click();
    };

    const lock = n.secure && n.secure !== "OPEN" ? "🔒" : "🔓";
    row.innerHTML = `
          <div class="icon">${lock}</div>
          <div style="flex:1">
            <div class="ssid">${n.ssid || "&lt;hidden&gt;"}</div>
            <div class="muted">${n.rssi} dBm • ch ${n.channel}</div>
          </div>
          <div class="pill">${signalLabel(n.rssi)}</div>
        `;
    listEl.appendChild(row);
  });

  // Auto-select first item if none is selected
  if (selectedIndex < 0 && view.length) {
    const firstReal = networks.indexOf(view[0]);
    setSelected(firstReal);
  }
}

function setSelected(i) {
  selectedIndex = i;
  const n = networks[i];
  if (!n) {
    selSsid.textContent = "None";
    selSec.textContent = "—";
    selCh.textContent = "—";
    selRssi.textContent = "—";
    drawBars(-1000);
    pwInput.value = "";
    pwInput.disabled = true;
    return;
  }
  selSsid.textContent = n.ssid || "<hidden>";
  selSec.textContent = n.secure || "UNKNOWN";
  selCh.textContent = n.channel ?? "—";
  selRssi.textContent = `${n.rssi} dBm`;
  drawBars(n.rssi);
  pwInput.disabled = n.secure === "OPEN";
  if (n.secure === "OPEN") pwInput.value = "";
}

// Helpers: RSSI → bars / label
function signalLabel(rssi) {
  if (rssi >= -50) return "Excellent";
  if (rssi >= -60) return "Good";
  if (rssi >= -67) return "OK";
  if (rssi >= -75) return "Weak";
  return "Poor";
}
function drawBars(rssi) {
  // 5 bars: thresholds roughly aligned to Wi-Fi guidance
  const levels = [
    -75, // bar1
    -67, // bar2
    -60, // bar3
    -55, // bar4
    -50, // bar5
  ];
  bars.forEach((b, idx) => {
    if (rssi >= levels[idx]) b.classList.add("on");
    else b.classList.remove("on");
  });
}

let ws;
function connectWS() {
  const host = window.location.hostname || window.location.host;
  const url = `ws://${host}:81/`; // WebSocket is on port 81
  ws = new WebSocket(url);

  ws.onopen = () => {
    setBadge("WIFI_ONLY");
  }; // temp until first payload arrives
  ws.onmessage = (ev) => {
    try {
      const data = JSON.parse(ev.data);
      setBadge(data.status || "DISCONNECTED");
      ipEl.textContent = "IP: " + (data.ip || "—");
      rsEl.textContent =
        "RSSI: " + (typeof data.rssi === "number" ? data.rssi + " dBm" : "—");
    } catch (_) {}
  };
  ws.onclose = () => {
    setBadge("DISCONNECTED");
    ipEl.textContent = "IP: —";
    rsEl.textContent = "RSSI: —";
    setTimeout(connectWS, 2000); // auto-reconnect
  };
  ws.onerror = () => ws.close();
}

connectWS();

// Placeholder actions
document.getElementById("connectBtn").addEventListener("click", async () => {
  const n = networks[selectedIndex];
  if (!n) return alert("Select a network first.");
  if (n.secure !== "OPEN" && !pwInput.value) return alert("Enter password.");
  // TODO: POST to your /wifi/connect endpoint with { ssid, password }
  connectSelected();
});
document.getElementById("forgetBtn").addEventListener("click", async () => {
  const n = networks[selectedIndex];
  if (!n) return alert("Select a network first.");
  // TODO: call your /wifi/forget endpoint
  alert(`Would forget "${n.ssid}". Implement /wifi/forget on the ESP.`);
});
