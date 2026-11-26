const API_BASE = "http://localhost:8080/api";

let currentUser = { role: "admin", name: "Dispatcher" };
let backendOnline = false;
let mapInstance = null;
let mapLayerGroup = null;
let charts = {};

let state = {
  emergencies: [
    {
      id: "EMG-1001",
      type: "Medical Emergency",
      severity: "Critical",
      location: "Vashi Sector 17",
      description: "Cardiac distress reported near bus depot",
      status: "Assigned",
      lat: 19.0771,
      lng: 72.9986,
      assignedResourceId: "AMB-01",
      assignedHospitalId: "HOSP-03",
      timestamp: "2026-11-26 22:45:00"
    }
  ],
  resources: [
    { id: "AMB-01", name: "LifeLine ALS Ambulance #1", category: "Ambulance", available: false, assignedIncidentId: "EMG-1001", lat: 19.0760, lng: 72.8777, missionsCompleted: 14 },
    { id: "AMB-02", name: "RapidCare ICU Van #2", category: "Ambulance", available: true, assignedIncidentId: "None", lat: 19.1136, lng: 72.8697, missionsCompleted: 9 },
    { id: "RSC-01", name: "Alpha Urban Rescue Squad", category: "RescueTeam", available: true, assignedIncidentId: "None", lat: 19.0330, lng: 73.0297, missionsCompleted: 11 },
    { id: "FIR-01", name: "Metro Heavy Fire Tender #1", category: "FireTruck", available: true, assignedIncidentId: "None", lat: 19.0728, lng: 72.8826, missionsCompleted: 7 }
  ],
  hospitals: [
    { id: "HOSP-01", name: "KEM Trauma & Specialty Hospital", location: "Parel", availableBeds: 45, icuBeds: 12, facilities: "24x7 Trauma & ICU", contact: "022-24107000", lat: 19.0010, lng: 72.8417 },
    { id: "HOSP-02", name: "Fortis Emergency & Critical Care", location: "Mulund/Thane", availableBeds: 30, icuBeds: 8, facilities: "Cardiac ICU & Surgery", contact: "022-67994444", lat: 19.1726, lng: 72.9425 },
    { id: "HOSP-03", name: "MGM Super Specialty Center", location: "Vashi", availableBeds: 38, icuBeds: 10, facilities: "Trauma & Orthopedics", contact: "022-61526666", lat: 19.0771, lng: 72.9986 }
  ],
  alerts: [
    "[Critical] EMG-1001 (Medical Emergency) at Vashi Sector 17 -> Assigned LifeLine ALS Ambulance #1"
  ]
};

function showToast(msg) {
  const el = document.getElementById("toastBanner");
  el.textContent = msg;
  el.classList.remove("hidden");
  clearTimeout(showToast._t);
  showToast._t = setTimeout(() => el.classList.add("hidden"), 3500);
}

// --- LOGIN / ROLE HANDLING ---
document.querySelectorAll(".role-btn").forEach((btn) => {
  btn.addEventListener("click", () => {
    document.querySelectorAll(".role-btn").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");
    const role = btn.dataset.role;
    document.getElementById("loginUsername").value =
      role === "admin" ? "admin@resqflow.local" : "citizen@resqflow.local";
  });
});

document.getElementById("loginForm").addEventListener("submit", (e) => {
  e.preventDefault();
  const activeRoleBtn = document.querySelector(".role-btn.active");
  const role = activeRoleBtn ? activeRoleBtn.dataset.role : "admin";
  const username = document.getElementById("loginUsername").value.trim() || "Operator";

  currentUser = {
    role,
    name: username.split("@")[0]
  };

  document.getElementById("loginModal").classList.add("hidden");
  document.getElementById("appShell").classList.remove("hidden");
  applyRolePermissions();
  initMapIfNeeded();
  syncFromBackend();
  showToast(`Logged in as ${role.toUpperCase()} (${currentUser.name})`);
});

document.getElementById("switchRoleBtn").addEventListener("click", () => {
  document.getElementById("appShell").classList.add("hidden");
  document.getElementById("loginModal").classList.remove("hidden");
});

function applyRolePermissions() {
  const badge = document.getElementById("activeRoleBadge");
  const nameEl = document.getElementById("activeUserName");
  const isAdmin = currentUser.role === "admin";

  badge.textContent = isAdmin ? "ADMIN" : "USER";
  badge.className = `role-pill ${isAdmin ? "admin-pill" : "user-pill"}`;
  nameEl.textContent = currentUser.name;

  document.querySelectorAll(".admin-only-box").forEach((el) => {
    el.style.display = isAdmin ? "block" : "none";
  });
}

// --- NAVIGATION ---
document.querySelectorAll(".nav-item").forEach((btn) => {
  btn.addEventListener("click", () => {
    document.querySelectorAll(".nav-item").forEach((b) => b.classList.remove("active"));
    btn.classList.add("active");

    const target = btn.dataset.section;
    document.querySelectorAll(".view-section").forEach((sec) => sec.classList.remove("active"));
    document.getElementById(`section-${target}`).classList.add("active");

    if (target === "mapView") {
      initMapIfNeeded();
      setTimeout(() => mapInstance && mapInstance.invalidateSize(), 120);
      renderMapMarkers();
    }
  });
});

document.getElementById("quickEmergencyBtn").addEventListener("click", () => {
  document.querySelector('.nav-item[data-section="incidents"]').click();
  document.getElementById("emLocation").focus();
});

document.getElementById("refreshBtn").addEventListener("click", () => syncFromBackend());

// --- BACKEND SYNC ---
async function syncFromBackend() {
  const dot = document.getElementById("backendDot");
  const statusText = document.getElementById("backendStatusText");
  try {
    const res = await fetch(`${API_BASE}/state`);
    if (!res.ok) throw new Error("API unreachable");
    const data = await res.json();
    state.emergencies = data.emergencies || [];
    state.resources = data.resources || [];
    state.hospitals = data.hospitals || [];
    state.alerts = data.alerts || state.alerts;
    backendOnline = true;
    dot.className = "status-dot ok";
    statusText.textContent = "C++ + MongoDB Connected";
  } catch {
    backendOnline = false;
    dot.className = "status-dot warn";
    statusText.textContent = "Frontend Preview (API Offline)";
  }
  renderAll();
}

// --- INCIDENTS CRUD ---
document.getElementById("emergencyForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  const payload = {
    type: document.getElementById("emType").value,
    severity: document.getElementById("emSeverity").value,
    location: document.getElementById("emLocation").value.trim(),
    lat: parseFloat(document.getElementById("emLat").value),
    lng: parseFloat(document.getElementById("emLng").value),
    description: document.getElementById("emDesc").value.trim(),
    autoAllocate: true
  };

  if (backendOnline) {
    const res = await fetch(`${API_BASE}/emergencies`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload)
    });
    const out = await res.json();
    if (out.allocation && out.allocation.explanation) {
      document.getElementById("latestAllocationText").textContent = out.allocation.explanation;
    }
    await syncFromBackend();
    showToast("Emergency registered & allocated via C++ backend!");
  } else {
    const newId = "EMG-" + (1000 + state.emergencies.length + 1);
    const availRes = state.resources.find((r) => r.available);
    if (availRes) {
      availRes.available = false;
      availRes.assignedIncidentId = newId;
    }
    const newEm = {
      id: newId,
      ...payload,
      status: availRes ? "Assigned" : "Active",
      assignedResourceId: availRes ? availRes.id : "None",
      timestamp: new Date().toISOString().slice(0, 19).replace("T", " ")
    };
    state.emergencies.unshift(newEm);
    const exp = availRes
      ? `[Preview Mode] Allocated ${availRes.name} (${availRes.id}) to ${newId} at ${payload.location}.`
      : `[Preview Mode] No idle resource available for ${newId}; queued.`;
    document.getElementById("latestAllocationText").textContent = exp;
    state.alerts.unshift(`[${payload.severity}] ${newId} (${payload.type}) at ${payload.location}`);
    renderAll();
    showToast("Emergency added in Frontend Preview mode!");
  }

  e.target.reset();
});

async function resolveIncident(id) {
  if (currentUser.role !== "admin") {
    showToast("Only Admin can resolve emergencies.");
    return;
  }
  if (backendOnline) {
    await fetch(`${API_BASE}/emergencies/${id}`, {
      method: "PUT",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ status: "Resolved" })
    });
    await syncFromBackend();
  } else {
    const em = state.emergencies.find((x) => x.id === id);
    if (em) {
      em.status = "Resolved";
      state.resources.forEach((r) => {
        if (r.assignedIncidentId === id || r.id === em.assignedResourceId) {
          r.available = true;
          r.assignedIncidentId = "None";
          r.missionsCompleted = (r.missionsCompleted || 0) + 1;
        }
      });
      em.assignedResourceId = "None";
    }
    renderAll();
  }
  showToast(`Incident ${id} marked Resolved; resources released.`);
}

async function deleteIncident(id) {
  if (currentUser.role !== "admin") {
    showToast("Only Admin can delete emergencies.");
    return;
  }
  if (backendOnline) {
    await fetch(`${API_BASE}/emergencies/${id}`, { method: "DELETE" });
    await syncFromBackend();
  } else {
    state.emergencies = state.emergencies.filter((x) => x.id !== id);
    renderAll();
  }
  showToast(`Incident ${id} removed.`);
}

// --- RESOURCES CRUD ---
document.getElementById("resourceForm").addEventListener("submit", async (e) => {
  e.preventDefault();
  if (currentUser.role !== "admin") {
    showToast("Only Admin can add resources.");
    return;
  }
  const payload = {
    id: document.getElementById("resId").value.trim(),
    name: document.getElementById("resName").value.trim(),
    category: document.getElementById("resCategory").value,
    lat: parseFloat(document.getElementById("resLat").value),
    lng: parseFloat(document.getElementById("resLng").value)
  };

  if (backendOnline) {
    await fetch(`${API_BASE}/resources`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload)
    });
    await syncFromBackend();
  } else {
    state.resources.push({ ...payload, available: true, assignedIncidentId: "None", missionsCompleted: 0 });
    renderAll();
  }
  e.target.reset();
  showToast(`Resource ${payload.id} added.`);
});

async function deleteResource(id) {
  if (currentUser.role !== "admin") return;
  if (backendOnline) {
    await fetch(`${API_BASE}/resources/${id}`, { method: "DELETE" });
    await syncFromBackend();
  } else {
    state.resources = state.resources.filter((r) => r.id !== id);
    renderAll();
  }
  showToast(`Resource ${id} deleted.`);
}

// --- RENDERING ---
function renderAll() {
  renderKPIs();
  renderIncidentsTable();
  renderResourcesTable();
  renderHospitalsTable();
  renderAlerts();
  renderReports();
  renderCharts();
  renderMapMarkers();
}

function renderKPIs() {
  const total = state.emergencies.length;
  const active = state.emergencies.filter((e) => e.status !== "Resolved").length;
  const availAmb = state.resources.filter((r) => r.category === "Ambulance" && r.available).length;
  const availRes = state.resources.filter((r) => r.category === "RescueTeam" && r.available).length;
  const deployed = state.resources.filter((r) => !r.available).length;
  const critical = state.emergencies.filter((e) => e.severity === "Critical" && e.status !== "Resolved").length;
  const totalBeds = state.hospitals.reduce((acc, h) => acc + (h.availableBeds || 0), 0);

  document.getElementById("kpiTotal").textContent = total;
  document.getElementById("kpiActive").textContent = active;
  document.getElementById("kpiAmbulances").textContent = availAmb;
  document.getElementById("kpiRescue").textContent = availRes;
  document.getElementById("kpiBeds").textContent = totalBeds;
  document.getElementById("kpiDeployed").textContent = deployed;
  document.getElementById("kpiCritical").textContent = critical;
}

function renderIncidentsTable() {
  const q = (document.getElementById("incidentSearch")?.value || "").toLowerCase();
  const sevFilter = document.getElementById("severityFilter")?.value || "ALL";
  const tbody = document.getElementById("incidentsTableBody");
  tbody.innerHTML = "";

  const filtered = state.emergencies.filter((e) => {
    const matchSev = sevFilter === "ALL" || e.severity === sevFilter;
    const matchText =
      e.id.toLowerCase().includes(q) ||
      e.location.toLowerCase().includes(q) ||
      e.type.toLowerCase().includes(q);
    return matchSev && matchText;
  });

  if (!filtered.length) {
    tbody.innerHTML = `<tr><td colspan="7" class="muted">No matching emergency incidents.</td></tr>`;
    return;
  }

  filtered.forEach((e) => {
    const tr = document.createElement("tr");
    const isAdmin = currentUser.role === "admin";
    tr.innerHTML = `
      <td><strong>${e.id}</strong></td>
      <td>${e.type}</td>
      <td><span class="pill sev-${e.severity}">${e.severity}</span></td>
      <td>${e.location}</td>
      <td>${e.assignedResourceId || "None"}</td>
      <td>${e.status}</td>
      <td>
        ${
          isAdmin && e.status !== "Resolved"
            ? `<button class="btn btn-success" onclick="resolveIncident('${e.id}')">Resolve</button>`
            : ""
        }
        ${
          isAdmin
            ? `<button class="btn btn-ghost" onclick="deleteIncident('${e.id}')">Del</button>`
            : `<span class="muted">View Only</span>`
        }
      </td>
    `;
    tbody.appendChild(tr);
  });
}

function renderResourcesTable() {
  const tbody = document.getElementById("resourcesTableBody");
  tbody.innerHTML = "";
  const isAdmin = currentUser.role === "admin";

  state.resources.forEach((r) => {
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td><strong>${r.id}</strong></td>
      <td>${r.name}</td>
      <td>${r.category}</td>
      <td>${r.available ? '<span class="pill sev-Low">Available</span>' : '<span class="pill sev-High">Deployed</span>'}</td>
      <td>${r.assignedIncidentId || "None"}</td>
      <td>${r.missionsCompleted || 0}</td>
      <td>${isAdmin ? `<button class="btn btn-ghost" onclick="deleteResource('${r.id}')">Del</button>` : '<span class="muted">-</span>'}</td>
    `;
    tbody.appendChild(tr);
  });
}

function renderHospitalsTable() {
  const tbody = document.getElementById("hospitalsTableBody");
  tbody.innerHTML = "";
  state.hospitals.forEach((h) => {
    const tr = document.createElement("tr");
    tr.innerHTML = `
      <td>${h.id}</td>
      <td><strong>${h.name}</strong></td>
      <td>${h.location}</td>
      <td>${h.availableBeds}</td>
      <td>${h.icuBeds}</td>
      <td>${h.facilities}</td>
      <td>${h.contact}</td>
    `;
    tbody.appendChild(tr);
  });
}

function renderAlerts() {
  const list = document.getElementById("alertsList");
  list.innerHTML = "";
  if (!state.alerts.length) {
    list.innerHTML = `<li class="muted">No active alerts.</li>`;
    return;
  }
  state.alerts.slice().reverse().forEach((msg) => {
    const li = document.createElement("li");
    li.textContent = msg;
    list.appendChild(li);
  });
}

document.getElementById("clearAlertsBtn").addEventListener("click", () => {
  state.alerts = [];
  renderAlerts();
});

function renderReports() {
  const total = state.emergencies.length;
  const resolved = state.emergencies.filter((e) => e.status === "Resolved").length;
  const pending = total - resolved;
  document.getElementById("reportSummaryGrid").innerHTML = `
    <div class="kpi-card"><span>Total Incidents</span><strong>${total}</strong></div>
    <div class="kpi-card success-border"><span>Resolved</span><strong>${resolved}</strong></div>
    <div class="kpi-card warn-border"><span>Pending / Active</span><strong>${pending}</strong></div>
    <div class="kpi-card info-border"><span>Total Units</span><strong>${state.resources.length}</strong></div>
  `;
}

document.getElementById("downloadCsvBtn").addEventListener("click", () => {
  const rows = [["ID", "Type", "Severity", "Location", "Status", "AssignedResource", "Timestamp"]];
  state.emergencies.forEach((e) => {
    rows.push([e.id, e.type, e.severity, e.location, e.status, e.assignedResourceId || "None", e.timestamp || ""]);
  });
  const csvContent = "data:text/csv;charset=utf-8," + rows.map((r) => r.map((c) => `"${c}"`).join(",")).join("\n");
  const link = document.createElement("a");
  link.setAttribute("href", encodeURI(csvContent));
  link.setAttribute("download", "resqflow_incidents_report.csv");
  document.body.appendChild(link);
  link.click();
  document.body.removeChild(link);
  showToast("CSV report downloaded.");
});

document.getElementById("incidentSearch").addEventListener("input", renderIncidentsTable);
document.getElementById("severityFilter").addEventListener("change", renderIncidentsTable);

// --- CHARTS ---
function renderCharts() {
  if (typeof Chart === "undefined") return;
  const typeCounts = {};
  state.emergencies.forEach((e) => {
    typeCounts[e.type] = (typeCounts[e.type] || 0) + 1;
  });

  const availCount = state.resources.filter((r) => r.available).length;
  const busyCount = state.resources.length - availCount;

  upsertChart("typeChart", "doughnut", Object.keys(typeCounts), Object.values(typeCounts), "Incidents");
  upsertChart(
    "trendChart",
    "bar",
    ["Critical", "High", "Medium", "Low"],
    ["Critical", "High", "Medium", "Low"].map((s) => state.emergencies.filter((e) => e.severity === s).length),
    "By Severity"
  );
  upsertChart("resourceChart", "pie", ["Available", "Deployed"], [availCount, busyCount], "Units");
  upsertChart("responseChart", "line", ["Zone A", "Zone B", "Zone C", "Zone D"], [5.8, 7.1, 6.2, 5.4], "Avg Mins");
}

function upsertChart(canvasId, type, labels, data, label) {
  const ctx = document.getElementById(canvasId);
  if (!ctx) return;
  if (charts[canvasId]) charts[canvasId].destroy();
  charts[canvasId] = new Chart(ctx, {
    type,
    data: {
      labels: labels.length ? labels : ["None"],
      datasets: [{
        label,
        data: data.length ? data : [0],
        backgroundColor: ["#06b6d4", "#3b82f6", "#f59e0b", "#ef4444", "#10b981"],
        borderColor: "#111827",
        borderWidth: 1
      }]
    },
    options: {
      responsive: true,
      plugins: { legend: { labels: { color: "#e6edf7" } } }
    }
  });
}

// --- MAP ---
function initMapIfNeeded() {
  if (mapInstance || typeof L === "undefined") return;
  mapInstance = L.map("liveMap").setView([19.076, 72.92], 11);
  L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
    attribution: "&copy; OpenStreetMap"
  }).addTo(mapInstance);
  mapLayerGroup = L.layerGroup().addTo(mapInstance);
}

function renderMapMarkers() {
  if (!mapInstance || !mapLayerGroup) return;
  mapLayerGroup.clearLayers();

  state.emergencies.forEach((e) => {
    if (e.lat && e.lng) {
      L.circleMarker([e.lat, e.lng], { radius: 9, color: "#ef4444", fillColor: "#ef4444", fillOpacity: 0.75 })
        .bindPopup(`<strong>${e.id}</strong>: ${e.type} (${e.severity})<br/>${e.location}`)
        .addTo(mapLayerGroup);
    }
  });

  state.resources.forEach((r) => {
    if (r.lat && r.lng) {
      L.circleMarker([r.lat, r.lng], { radius: 7, color: "#06b6d4", fillColor: "#06b6d4", fillOpacity: 0.85 })
        .bindPopup(`<strong>${r.name}</strong> (${r.category})<br/>Status: ${r.available ? "Available" : "Deployed"}`)
        .addTo(mapLayerGroup);
    }
  });

  state.hospitals.forEach((h) => {
    if (h.lat && h.lng) {
      L.circleMarker([h.lat, h.lng], { radius: 8, color: "#10b981", fillColor: "#10b981", fillOpacity: 0.85 })
        .bindPopup(`<strong>${h.name}</strong><br/>Beds: ${h.availableBeds} | ICU: ${h.icuBeds}`)
        .addTo(mapLayerGroup);
    }
  });
}