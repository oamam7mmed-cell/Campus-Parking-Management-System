const state = {
  user: null,
  activeView: null,
  sessionSeconds: 15 * 60,
  timerHandle: null,
};

// ============================================================================
// API & Toast Helpers
// ============================================================================

async function api(path, method = "GET", body = null) {
  const opts = { method, headers: {}, credentials: "same-origin" };
  if (body !== null) {
    opts.headers["Content-Type"] = "application/json";
    opts.body = JSON.stringify(body);
  }
  const res = await fetch(path, opts);
  const data = await res.json().catch(() => ({ ok: false, message: "Invalid server response" }));
  if (res.status === 401 && state.user) {
    toast(data.message || "Session expired.", false);
    handleLogoutUI();
  } else if (state.user) {
    state.sessionSeconds = 15 * 60;
  }
  return { status: res.status, data };
}

function toast(msg, ok = true) {
  const container = document.getElementById("toast-container");
  const el = document.createElement("div");
  el.className = `toast ${ok ? "ok" : "err"}`;
  el.textContent = msg;
  container.appendChild(el);
  setTimeout(() => el.remove(), 4200);
}

function esc(str) {
  return String(str ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function statusBadge(status) {
  const s = String(status || "");
  if (["Approved", "Paid", "Available", "Allowed"].includes(s)) return `<span class="badge badge-green">${esc(s)}</span>`;
  if (["Pending", "Under Appeal", "Reserved"].includes(s)) return `<span class="badge badge-amber">${esc(s)}</span>`;
  if (["Rejected", "Unpaid", "Occupied", "Denied", "Expired", "Cancelled"].includes(s)) return `<span class="badge badge-red">${esc(s)}</span>`;
  return `<span class="badge badge-slate">${esc(s)}</span>`;
}

// ============================================================================
// Modal Helpers
// ============================================================================

function openModal(title, html) {
  document.getElementById("modal-title").textContent = title;
  document.getElementById("modal-body").innerHTML = html;
  document.getElementById("modal-backdrop").classList.remove("hidden");
}

function closeModal() {
  document.getElementById("modal-backdrop").classList.add("hidden");
}

document.getElementById("modal-close").addEventListener("click", closeModal);
document.getElementById("modal-backdrop").addEventListener("click", (e) => {
  if (e.target.id === "modal-backdrop") closeModal();
});

// ============================================================================
// Session & Role Navigation
// ============================================================================

function getMenuForRole(role) {
  if (role === "Student" || role === "Faculty Staff") {
    return [
      { id: "parking", label: "Parking Space Status (FR5)", sub: "Live campus parking availability" },
      { id: "vehicles", label: "My Vehicles (FR1)", sub: "Register and view your campus vehicles" },
      { id: "permits", label: "My Permits (FR2)", sub: "Submit, renew, or cancel parking permits" },
      { id: "fines", label: "My Fines & Appeals (UC14-16)", sub: "Pay fines (simulated) or submit appeals" },
    ];
  }
  if (role === "Security Officer") {
    return [
      { id: "gate", label: "Gate Access Control (FR7)", sub: "Scan plate & decide entry solely on permit status" },
      { id: "violations", label: "Record Violation (FR8)", sub: "Issue violations and view campus violation log" },
      { id: "parking", label: "Parking Space Status (FR5)", sub: "View all campus parking spaces" },
    ];
  }
  if (role === "Parking Administrator") {
    return [
      { id: "admin-permits", label: "Permit Approvals (FR3/FR4)", sub: "Approve or reject pending permit requests" },
      { id: "admin-appeals", label: "Violation Appeals (UC16)", sub: "Review and decide fine appeals" },
      { id: "parking", label: "Spaces & Zones (FR5/UC9)", sub: "Manage space states and add new slots" },
      { id: "reports", label: "Reports & Audit (UC17-19)", sub: "System analytics, security logs & retries" },
    ];
  }
  if (role === "Finance Office") {
    return [
      { id: "reports", label: "Financial Reports (UC18)", sub: "Revenue summary and fine collections" },
      { id: "payments", label: "Payment Logs (UC18)", sub: "Completed simulated payment transactions" },
      { id: "parking", label: "Parking Space Status (FR5)", sub: "Campus parking occupancy overview" },
    ];
  }
  return [
    { id: "reports", label: "Management Reports (UC19)", sub: "Campus occupancy and compliance overview" },
    { id: "parking", label: "Parking Space Status (FR5)", sub: "Live campus parking spaces" },
  ];
}

function startSessionTimer() {
  if (state.timerHandle) clearInterval(state.timerHandle);
  state.sessionSeconds = 15 * 60;
  state.timerHandle = setInterval(() => {
    state.sessionSeconds = Math.max(0, state.sessionSeconds - 1);
    const m = String(Math.floor(state.sessionSeconds / 60)).padStart(2, "0");
    const s = String(state.sessionSeconds % 60).padStart(2, "0");
    document.getElementById("session-timer").textContent = `Session: ${m}:${s}`;
  }, 1000);
}

function handleLoginSuccess(user) {
  state.user = user;
  document.getElementById("auth-screen").classList.add("hidden");
  document.getElementById("app-shell").classList.remove("hidden");
  document.getElementById("user-name").textContent = user.fullName;
  document.getElementById("user-id").textContent = `${user.userId} · ${user.email}`;
  document.getElementById("user-role-pill").textContent = user.role;

  const menu = getMenuForRole(user.role);
  const nav = document.getElementById("sidebar-nav");
  nav.innerHTML = menu
    .map((item) => `<button class="nav-item" data-view="${item.id}">${esc(item.label)}</button>`)
    .join("");
  nav.querySelectorAll(".nav-item").forEach((btn) => {
    btn.addEventListener("click", () => navigate(btn.dataset.view));
  });

  startSessionTimer();
  navigate(menu[0].id);
}

function handleLogoutUI() {
  state.user = null;
  if (state.timerHandle) clearInterval(state.timerHandle);
  document.getElementById("app-shell").classList.add("hidden");
  document.getElementById("auth-screen").classList.remove("hidden");
}

function navigate(viewId) {
  state.activeView = viewId;
  const menu = getMenuForRole(state.user.role);
  const item = menu.find((m) => m.id === viewId) || menu[0];
  document.getElementById("view-title").textContent = item.label;
  document.getElementById("view-subtitle").textContent = item.sub;
  document.querySelectorAll(".nav-item").forEach((b) => {
    b.classList.toggle("active", b.dataset.view === viewId);
  });

  const renderers = {
    parking: renderParkingView,
    vehicles: renderVehiclesView,
    permits: renderPermitsView,
    fines: renderFinesView,
    gate: renderGateView,
    violations: renderViolationsView,
    "admin-permits": renderAdminPermitsView,
    "admin-appeals": renderAdminAppealsView,
    reports: renderReportsView,
    payments: renderPaymentsView,
  };
  (renderers[viewId] || renderParkingView)();
}

// ============================================================================
// Views
// ============================================================================

async function renderParkingView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/parking/status");
  const isAdmin = state.user.role === "Parking Administrator";
  const spaces = data.spaces || [];

  const avail = spaces.filter((s) => s.status === "Available").length;
  const occ = spaces.filter((s) => s.status === "Occupied").length;
  const res = spaces.filter((s) => s.status === "Reserved").length;

  let html = `
    <div class="kpi-grid">
      <div class="kpi-card"><div class="kpi-label">Total Spaces</div><div class="kpi-value">${spaces.length}</div></div>
      <div class="kpi-card"><div class="kpi-label">Available</div><div class="kpi-value" style="color:var(--success)">${avail}</div></div>
      <div class="kpi-card"><div class="kpi-label">Occupied</div><div class="kpi-value" style="color:var(--danger)">${occ}</div></div>
      <div class="kpi-card"><div class="kpi-label">Reserved</div><div class="kpi-value" style="color:var(--warning)">${res}</div></div>
    </div>
  `;

  if (isAdmin) {
    html += `
      <section class="card">
        <h3>Add New Parking Space <span class="tag">UC9</span></h3>
        <form id="add-space-form" class="form-stack">
          <div class="form-row-3">
            <label><span>Zone ID</span><select id="sp-zone"><option value="Z1">Z1 (Student Main)</option><option value="Z2">Z2 (Faculty Reserved)</option><option value="Z3">Z3 (Visitor)</option></select></label>
            <label><span>Space Number</span><input id="sp-num" placeholder="e.g. S7" required /></label>
            <label><span>Space Type</span><select id="sp-type"><option>Standard</option><option>Faculty Priority</option><option>Visitor</option></select></label>
          </div>
          <div><button type="submit" class="btn btn-primary">Add Space</button></div>
        </form>
      </section>
    `;
  }

  html += `<section class="card"><h3>Live Parking Slots <span class="tag">FR5</span></h3>`;
  if (spaces.length === 0) {
    html += `<p class="muted" style="margin-top:10px">${esc(data.message || "No parking data available")}</p>`;
  } else {
    html += `<div class="parking-grid">` + spaces.map((s) => {
      let btns = "";
      if (isAdmin) {
        if (s.status === "Available") {
          btns = `<button class="btn btn-sm btn-danger" onclick="updateSpace('${esc(s.spaceId)}','occupy')">Occupy</button>
                  <button class="btn btn-sm btn-warning" onclick="updateSpace('${esc(s.spaceId)}','reserve')">Reserve</button>`;
        } else if (s.status === "Occupied") {
          btns = `<button class="btn btn-sm btn-success" onclick="updateSpace('${esc(s.spaceId)}','release')">Release</button>`;
        } else {
          btns = `<button class="btn btn-sm btn-danger" onclick="updateSpace('${esc(s.spaceId)}','occupy')">Occupy</button>
                  <button class="btn btn-sm btn-outline" onclick="updateSpace('${esc(s.spaceId)}','cancel_reservation')">Unreserve</button>`;
        }
      }
      return `
        <div class="space-card status-${esc(s.status)}">
          <div class="space-top">
            <span class="space-num">${esc(s.spaceNumber)}</span>
            ${statusBadge(s.status)}
          </div>
          <div class="muted">Zone ${esc(s.zoneId)} &middot; ${esc(s.spaceType)}</div>
          ${s.reservedFor ? `<div class="muted">Reserved: <strong>${esc(s.reservedFor)}</strong></div>` : ""}
          ${btns ? `<div class="actions" style="margin-top:6px">${btns}</div>` : ""}
        </div>`;
    }).join("") + `</div>`;
  }
  html += `</section>`;
  root.innerHTML = html;

  if (isAdmin) {
    document.getElementById("add-space-form").addEventListener("submit", async (e) => {
      e.preventDefault();
      const { data: r } = await api("/api/parking/spaces", "POST", {
        zoneId: document.getElementById("sp-zone").value,
        spaceNumber: document.getElementById("sp-num").value,
        spaceType: document.getElementById("sp-type").value,
      });
      toast(r.message, r.ok);
      if (r.ok) renderParkingView();
    });
  }
}

window.updateSpace = async function (spaceId, action) {
  const { data } = await api("/api/parking/space-state", "POST", {
    spaceId,
    action,
    reservedFor: action === "reserve" ? "Faculty Staff" : "",
  });
  toast(data.message, data.ok);
  if (data.ok) renderParkingView();
};

async function renderVehiclesView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/vehicles");
  const list = data.vehicles || [];

  root.innerHTML = `
    <section class="card">
      <h3>Register a Vehicle <span class="tag">FR1 &middot; UC2</span></h3>
      <form id="veh-form" class="form-stack">
        <div class="form-row">
          <label><span>License Plate *</span><input id="v-plate" placeholder="e.g. ABC123" /></label>
          <label><span>Make</span><input id="v-make" placeholder="e.g. Toyota" /></label>
        </div>
        <div class="form-row">
          <label><span>Model *</span><input id="v-model" placeholder="e.g. Corolla" /></label>
          <label><span>Color *</span><input id="v-color" placeholder="e.g. White" /></label>
        </div>
        <div><button type="submit" class="btn btn-primary">Register Vehicle</button></div>
      </form>
    </section>

    <section class="card">
      <h3>My Registered Vehicles (${list.length})</h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>Plate</th><th>Make</th><th>Model</th><th>Color</th><th>Owner ID</th></tr></thead>
          <tbody>
            ${list.length ? list.map((v) => `<tr><td><strong>${esc(v.plateNumber)}</strong></td><td>${esc(v.make)}</td><td>${esc(v.model)}</td><td>${esc(v.color)}</td><td>${esc(v.ownerId)}</td></tr>`).join("") : `<tr><td colspan="5" class="muted">No vehicles registered yet.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;

  document.getElementById("veh-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data: r } = await api("/api/vehicles", "POST", {
      plate: document.getElementById("v-plate").value,
      make: document.getElementById("v-make").value,
      model: document.getElementById("v-model").value,
      color: document.getElementById("v-color").value,
    });
    toast(r.message, r.ok);
    if (r.ok) renderVehiclesView();
  });
}

async function renderPermitsView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/permits");
  const list = data.permits || [];
  const isFaculty = state.user.role === "Faculty Staff";

  root.innerHTML = `
    <section class="card">
      <h3>Submit Permit Request <span class="tag">FR2 &middot; UC3</span></h3>
      <p class="muted">Vehicle plate, model, and color must exactly match a registered vehicle.</p>
      <form id="permit-form" class="form-stack">
        <div class="form-row-3">
          <label><span>License Plate *</span><input id="p-plate" placeholder="e.g. ABC123" /></label>
          <label><span>Vehicle Model *</span><input id="p-model" placeholder="e.g. Corolla" /></label>
          <label><span>Vehicle Color *</span><input id="p-color" placeholder="e.g. White" /></label>
        </div>
        <div class="form-row-3">
          <label><span>Preferred Zone</span><select id="p-zone"><option value="Z1">Z1 (Student Main)</option><option value="Z2" ${isFaculty ? "selected" : ""}>Z2 (Faculty Reserved)</option></select></label>
          <label><span>Duration (Days)</span><input type="number" id="p-days" value="120" min="30" max="365" /></label>
          <label><span>${isFaculty ? "Department" : "Semester"}</span><input id="p-meta" value="${isFaculty ? "Computer Science" : "Fall 2026"}" /></label>
        </div>
        <div><button type="submit" class="btn btn-primary">Submit Permit Request</button></div>
      </form>
    </section>

    <section class="card">
      <h3>My Permits (${list.length})</h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>ID</th><th>Type</th><th>Plate</th><th>Zone</th><th>Valid Until</th><th>Fee</th><th>Status</th><th>Actions</th></tr></thead>
          <tbody>
            ${list.length ? list.map((p) => `
              <tr>
                <td><strong>${esc(p.permitId)}</strong></td>
                <td>${esc(p.permitType)}</td>
                <td>${esc(p.vehiclePlate)}</td>
                <td>${esc(p.zoneId)}</td>
                <td>${esc(p.expiryDate)}</td>
                <td>$${esc(p.fee)}</td>
                <td>${statusBadge(p.status)}${p.rejectionReason ? `<div class="muted">${esc(p.rejectionReason)}</div>` : ""}</td>
                <td class="actions">
                  ${p.status === "Approved" || p.status === "Expired" ? `<button class="btn btn-sm btn-outline" onclick="renewPermit('${esc(p.permitId)}')">Renew</button>` : ""}
                  ${p.status === "Pending" || p.status === "Approved" ? `<button class="btn btn-sm btn-danger" onclick="cancelPermit('${esc(p.permitId)}')">Cancel</button>` : ""}
                </td>
              </tr>`).join("") : `<tr><td colspan="8" class="muted">No permits found.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;

  document.getElementById("permit-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data: r } = await api("/api/permits", "POST", {
      plate: document.getElementById("p-plate").value,
      model: document.getElementById("p-model").value,
      color: document.getElementById("p-color").value,
      zoneId: document.getElementById("p-zone").value,
      durationDays: Number(document.getElementById("p-days").value),
      semester: isFaculty ? "Fall 2026" : document.getElementById("p-meta").value,
      department: isFaculty ? document.getElementById("p-meta").value : "General",
      reservedAccess: isFaculty,
    });
    toast(r.message, r.ok);
    if (r.ok) renderPermitsView();
  });
}

window.renewPermit = async function (permitId) {
  const { data } = await api("/api/permits/renew", "POST", { permitId, extendDays: 120 });
  toast(data.message, data.ok);
  if (data.ok) renderPermitsView();
};

window.cancelPermit = async function (permitId) {
  const { data } = await api("/api/permits/cancel", "POST", { permitId });
  toast(data.message, data.ok);
  if (data.ok) renderPermitsView();
};

async function renderFinesView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/violations");
  const list = data.violations || [];

  root.innerHTML = `
    <section class="card">
      <h3>My Violations &amp; Fines (${list.length}) <span class="tag">UC14 &middot; UC15 &middot; UC16</span></h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>Fine ID</th><th>Plate</th><th>Violation</th><th>Date</th><th>Amount</th><th>Status</th><th>Actions</th></tr></thead>
          <tbody>
            ${list.length ? list.map((v) => `
              <tr>
                <td><strong>${esc(v.fineId)}</strong></td>
                <td>${esc(v.vehiclePlate)}</td>
                <td>${esc(v.violationType)}</td>
                <td>${esc(v.timestamp)}</td>
                <td><strong>$${esc(v.amount)}</strong></td>
                <td>${statusBadge(v.status)}${v.appealReason ? `<div class="muted">Appeal: ${esc(v.appealReason)}</div>` : ""}</td>
                <td class="actions">
                  ${v.status === "Unpaid" ? `
                    <button class="btn btn-sm btn-success" onclick="openPayModal('${esc(v.fineId)}','${esc(v.amount)}')">Pay (Simulated)</button>
                    <button class="btn btn-sm btn-outline" onclick="openAppealModal('${esc(v.fineId)}')">Appeal</button>` : "-"}
                </td>
              </tr>`).join("") : `<tr><td colspan="7" class="muted">You have no parking violations or fines.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;
}

window.openPayModal = function (fineId, amount) {
  openModal("Simulated Payment Gateway (UC15)", `
    <p class="muted">Paying fine <strong>${esc(fineId)}</strong> ($${esc(amount)}). No real card processing occurs.</p>
    <form id="pay-modal-form" class="form-stack">
      <label><span>Payment Method</span><select id="pay-method"><option>Simulated Card</option><option>Simulated Campus Wallet</option></select></label>
      <label><span>Gateway Simulation Outcome</span>
        <select id="pay-mode">
          <option value="success">Success (Approve Transaction)</option>
          <option value="failed">Failed (Declined Card)</option>
          <option value="timeout">Timeout (Gateway Unreachable)</option>
        </select>
      </label>
      <button type="submit" class="btn btn-success btn-block">Process Simulated Payment</button>
    </form>
  `);
  document.getElementById("pay-modal-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data } = await api("/api/fines/pay", "POST", {
      fineId,
      paymentMethod: document.getElementById("pay-method").value,
      simulationMode: document.getElementById("pay-mode").value,
    });
    toast(data.message, data.ok);
    closeModal();
    renderFinesView();
  });
};

window.openAppealModal = function (fineId) {
  openModal("Submit Violation Appeal (UC16)", `
    <p class="muted">Appeals must be submitted within 14 days of the violation date.</p>
    <form id="appeal-modal-form" class="form-stack">
      <label><span>Reason for Appeal *</span><textarea id="appeal-reason" rows="3" placeholder="Explain why this fine should be waived..." required></textarea></label>
      <button type="submit" class="btn btn-primary btn-block">Submit Appeal</button>
    </form>
  `);
  document.getElementById("appeal-modal-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data } = await api("/api/fines/appeal", "POST", {
      fineId,
      reason: document.getElementById("appeal-reason").value,
    });
    toast(data.message, data.ok);
    closeModal();
    renderFinesView();
  });
};

async function renderGateView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/gate/logs");
  const logs = data.logs || [];

  root.innerHTML = `
    <section class="card">
      <h3>Campus Gate Entry / Exit Check <span class="tag">FR7 &middot; UC11</span></h3>
      <p class="muted">Decision is based solely on valid Approved permit status (Table 8.3).</p>
      <form id="gate-form" class="form-stack">
        <div class="form-row">
          <label><span>License Plate *</span><input id="g-plate" placeholder="e.g. ABC123" required /></label>
          <label><span>Direction</span><select id="g-dir"><option>Entry</option><option>Exit</option></select></label>
        </div>
        <div><button type="submit" class="btn btn-primary">Verify &amp; Send Gate Command</button></div>
      </form>
      <div id="gate-result"></div>
    </section>

    <section class="card">
      <h3>Recent Gate Entry/Exit Logs (${logs.length}) <span class="tag">UC12</span></h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>Timestamp</th><th>Plate</th><th>Direction</th><th>Decision</th><th>Reason</th><th>Officer</th></tr></thead>
          <tbody>
            ${logs.length ? logs.slice().reverse().map((l) => `
              <tr><td>${esc(l.timestamp)}</td><td><strong>${esc(l.plateNumber)}</strong></td><td>${esc(l.direction)}</td><td>${statusBadge(l.decision)}</td><td>${esc(l.reason)}</td><td>${esc(l.officerId)}</td></tr>
            `).join("") : `<tr><td colspan="6" class="muted">No gate checks recorded yet.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;

  document.getElementById("gate-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data: r } = await api("/api/gate/check", "POST", {
      plate: document.getElementById("g-plate").value,
      direction: document.getElementById("g-dir").value,
    });
    toast(r.message, r.allowed);
    document.getElementById("gate-result").innerHTML =
      `<div class="gate-banner ${r.allowed ? "allowed" : "denied"}">${r.allowed ? "GATE OPEN — " : "GATE BLOCKED — "}${esc(r.message)}</div>`;
    setTimeout(renderGateView, 1400);
  });
}

async function renderViolationsView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/violations");
  const list = data.violations || [];
  const today = new Date().toISOString().slice(0, 10);

  root.innerHTML = `
    <section class="card">
      <h3>Record Parking Violation <span class="tag">FR8 &middot; UC13</span></h3>
      <form id="vio-form" class="form-stack">
        <div class="form-row">
          <label><span>Registered Plate *</span><input id="vio-plate" placeholder="e.g. ABC123" /></label>
          <label><span>Violation Type *</span>
            <select id="vio-type">
              <option value="Parking in a reserved space">Parking in a reserved space ($100)</option>
              <option value="No valid permit">No valid permit ($75)</option>
              <option value="Expired permit">Expired permit ($50)</option>
              <option value="Blocking driveway or fire lane">Blocking driveway or fire lane ($150)</option>
              <option value="Parking outside designated bay">Parking outside designated bay ($60)</option>
              <option value="Unauthorized zone parking">Unauthorized zone parking ($80)</option>
            </select>
          </label>
        </div>
        <div class="form-row-3">
          <label><span>Date *</span><input type="date" id="vio-date" value="${today}" /></label>
          <label><span>Time *</span><input type="time" id="vio-time" value="10:30" /></label>
          <label><span>Zone</span><select id="vio-zone"><option>Z1</option><option>Z2</option><option>Z3</option></select></label>
        </div>
        <div><button type="submit" class="btn btn-danger">Record Violation</button></div>
      </form>
    </section>

    <section class="card">
      <h3>Recorded Violations (${list.length})</h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>ID</th><th>Plate</th><th>Type</th><th>Timestamp</th><th>Fine</th><th>Status</th></tr></thead>
          <tbody>
            ${list.length ? list.map((v) => `
              <tr><td><strong>${esc(v.violationId)}</strong></td><td>${esc(v.vehiclePlate)}</td><td>${esc(v.violationType)}</td><td>${esc(v.timestamp)}</td><td>$${esc(v.amount)}</td><td>${statusBadge(v.status)}</td></tr>
            `).join("") : `<tr><td colspan="6" class="muted">No violations recorded yet.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;

  document.getElementById("vio-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data: r } = await api("/api/violations", "POST", {
      plate: document.getElementById("vio-plate").value,
      violationType: document.getElementById("vio-type").value,
      date: document.getElementById("vio-date").value,
      time: document.getElementById("vio-time").value,
      zoneId: document.getElementById("vio-zone").value,
    });
    toast(r.message, r.ok);
    if (r.ok) renderViolationsView();
  });
}

async function renderAdminPermitsView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/permits");
  const list = data.permits || [];
  const pending = list.filter((p) => p.status === "Pending");

  root.innerHTML = `
    <section class="card">
      <h3>Pending Permit Queue (${pending.length}) <span class="tag">FR3 &middot; FR4</span></h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>ID</th><th>Type</th><th>Plate</th><th>Owner</th><th>Zone</th><th>Fee</th><th>Actions</th></tr></thead>
          <tbody>
            ${pending.length ? pending.map((p) => `
              <tr>
                <td><strong>${esc(p.permitId)}</strong></td>
                <td>${esc(p.permitType)}</td>
                <td>${esc(p.vehiclePlate)}</td>
                <td>${esc(p.ownerId || "Visitor")}</td>
                <td>${esc(p.zoneId)}</td>
                <td>$${esc(p.fee)}</td>
                <td class="actions">
                  <button class="btn btn-sm btn-success" onclick="approvePermit('${esc(p.permitId)}')">Approve</button>
                  <button class="btn btn-sm btn-danger" onclick="openRejectModal('${esc(p.permitId)}')">Reject</button>
                </td>
              </tr>`).join("") : `<tr><td colspan="7" class="muted">No pending permit requests.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>

    <section class="card">
      <h3>All Permits (${list.length})</h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>ID</th><th>Type</th><th>Plate</th><th>Expiry</th><th>Status</th><th>Reason</th></tr></thead>
          <tbody>
            ${list.map((p) => `<tr><td>${esc(p.permitId)}</td><td>${esc(p.permitType)}</td><td>${esc(p.vehiclePlate)}</td><td>${esc(p.expiryDate)}</td><td>${statusBadge(p.status)}</td><td>${esc(p.rejectionReason || "-")}</td></tr>`).join("") || `<tr><td colspan="6" class="muted">No permits yet.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;
}

window.approvePermit = async function (permitId) {
  const { data } = await api("/api/permits/approve", "POST", { permitId });
  toast(data.message, data.ok);
  renderAdminPermitsView();
};

window.openRejectModal = function (permitId) {
  openModal("Reject Permit Request (FR4)", `
    <p class="muted">A non-empty rejection reason is mandatory (AT-10).</p>
    <form id="reject-modal-form" class="form-stack">
      <label><span>Rejection Reason *</span><textarea id="reject-reason" rows="3" placeholder="Enter reason for rejection..."></textarea></label>
      <button type="submit" class="btn btn-danger btn-block">Reject Permit</button>
    </form>
  `);
  document.getElementById("reject-modal-form").addEventListener("submit", async (e) => {
    e.preventDefault();
    const { data } = await api("/api/permits/reject", "POST", {
      permitId,
      reason: document.getElementById("reject-reason").value,
    });
    toast(data.message, data.ok);
    if (data.ok) {
      closeModal();
      renderAdminPermitsView();
    }
  });
};

async function renderAdminAppealsView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/violations");
  const appeals = (data.violations || []).filter((v) => v.status === "Under Appeal");

  root.innerHTML = `
    <section class="card">
      <h3>Fines Under Appeal (${appeals.length}) <span class="tag">UC16</span></h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>Fine ID</th><th>Plate</th><th>Violation</th><th>Amount</th><th>Appeal Reason</th><th>Decision</th></tr></thead>
          <tbody>
            ${appeals.length ? appeals.map((v) => `
              <tr>
                <td><strong>${esc(v.fineId)}</strong></td>
                <td>${esc(v.vehiclePlate)}</td>
                <td>${esc(v.violationType)}</td>
                <td>$${esc(v.amount)}</td>
                <td>${esc(v.appealReason)}</td>
                <td class="actions">
                  <button class="btn btn-sm btn-success" onclick="reviewAppeal('${esc(v.fineId)}', true)">Accept (Waive)</button>
                  <button class="btn btn-sm btn-danger" onclick="reviewAppeal('${esc(v.fineId)}', false)">Reject</button>
                </td>
              </tr>`).join("") : `<tr><td colspan="6" class="muted">No pending appeals.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;
}

window.reviewAppeal = async function (fineId, accept) {
  const { data } = await api("/api/fines/appeal/review", "POST", { fineId, accept });
  toast(data.message, data.ok);
  renderAdminAppealsView();
};

async function renderReportsView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/reports");
  if (!data.ok) {
    root.innerHTML = `<section class="card"><p>${esc(data.message)}</p></section>`;
    return;
  }
  const s = data.summary;
  const isAdmin = state.user.role === "Parking Administrator";

  let html = `
    <div class="kpi-grid">
      <div class="kpi-card"><div class="kpi-label">Registered Vehicles</div><div class="kpi-value">${s.totalVehicles}</div></div>
      <div class="kpi-card"><div class="kpi-label">Total Permits</div><div class="kpi-value">${s.totalPermits}</div></div>
      <div class="kpi-card"><div class="kpi-label">Occupancy Rate</div><div class="kpi-value">${s.occupancyRate}%</div></div>
      <div class="kpi-card"><div class="kpi-label">Violations</div><div class="kpi-value">${s.totalViolations}</div></div>
      <div class="kpi-card"><div class="kpi-label">Collected Fines</div><div class="kpi-value" style="color:var(--success)">$${s.paidFinesAmount}</div></div>
      <div class="kpi-card"><div class="kpi-label">Unpaid Fines</div><div class="kpi-value" style="color:var(--danger)">$${s.unpaidFinesAmount}</div></div>
    </div>
  `;

  if (isAdmin) {
    const sec = await api("/api/security-logs");
    const logs = sec.data.logs || [];
    html += `
      <section class="card">
        <div style="display:flex;justify-content:space-between;align-items:center">
          <h3>Security &amp; RBAC Audit Log (${logs.length}) <span class="tag">NFR3</span></h3>
          <button class="btn btn-sm btn-outline" id="retry-notif-btn">Retry Failed Notifications (NFR4)</button>
        </div>
        <div class="table-wrap">
          <table>
            <thead><tr><th>Timestamp</th><th>User</th><th>Role</th><th>Action</th><th>Outcome</th></tr></thead>
            <tbody>
              ${logs.length ? logs.slice().reverse().map((l) => `<tr><td>${esc(l.timestamp)}</td><td>${esc(l.userId)}</td><td>${esc(l.role)}</td><td>${esc(l.action)}</td><td>${statusBadge(l.outcome)}</td></tr>`).join("") : `<tr><td colspan="5" class="muted">No security violations logged.</td></tr>`}
            </tbody>
          </table>
        </div>
      </section>
    `;
  }

  root.innerHTML = html;
  if (isAdmin) {
    document.getElementById("retry-notif-btn").addEventListener("click", async () => {
      const { data: r } = await api("/api/notifications/retry", "POST", {});
      toast(r.message, r.ok);
    });
  }
}

async function renderPaymentsView() {
  const root = document.getElementById("view-content");
  const { data } = await api("/api/payments");
  const list = data.payments || [];

  root.innerHTML = `
    <section class="card">
      <h3>Simulated Payment Transactions (${list.length}) <span class="tag">UC18</span></h3>
      <div class="table-wrap">
        <table>
          <thead><tr><th>Payment ID</th><th>Fine ID</th><th>User</th><th>Amount</th><th>Method</th><th>Ref</th><th>Date</th></tr></thead>
          <tbody>
            ${list.length ? list.map((p) => `<tr><td><strong>${esc(p.paymentId)}</strong></td><td>${esc(p.fineId)}</td><td>${esc(p.userId)}</td><td>$${esc(p.amount)}</td><td>${esc(p.paymentMethod)}</td><td><code>${esc(p.transactionRef)}</code></td><td>${esc(p.paymentDate)}</td></tr>`).join("") : `<tr><td colspan="7" class="muted">No completed payments yet.</td></tr>`}
          </tbody>
        </table>
      </div>
    </section>
  `;
}

// ============================================================================
// Bootstrap Event Listeners
// ============================================================================

document.querySelectorAll(".chip").forEach((btn) => {
  btn.addEventListener("click", () => {
    document.getElementById("login-id").value = btn.dataset.id;
    document.getElementById("login-password").value = btn.dataset.pw;
  });
});

document.getElementById("login-form").addEventListener("submit", async (e) => {
  e.preventDefault();
  const { data } = await api("/api/login", "POST", {
    identifier: document.getElementById("login-id").value,
    password: document.getElementById("login-password").value,
  });
  toast(data.message, data.ok);
  if (data.ok && data.user) handleLoginSuccess(data.user);
});

document.getElementById("visitor-form").addEventListener("submit", async (e) => {
  e.preventDefault();
  const { data } = await api("/api/permits/temporary", "POST", {
    visitorName: document.getElementById("vis-name").value,
    phone: document.getElementById("vis-phone").value,
    plate: document.getElementById("vis-plate").value,
    model: document.getElementById("vis-model").value,
    color: document.getElementById("vis-color").value,
    visitDays: Number(document.getElementById("vis-days").value),
  });
  toast(data.message, data.ok);
  if (data.ok) e.target.reset();
});

document.getElementById("logout-btn").addEventListener("click", async () => {
  await api("/api/logout", "POST", {});
  toast("Signed out.", true);
  handleLogoutUI();
});

// Restore session on page refresh
(async function init() {
  const { data } = await api("/api/me");
  if (data.authenticated && data.user) {
    handleLoginSuccess(data.user);
  }
})();
