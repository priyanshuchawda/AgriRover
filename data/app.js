'use strict';

const el = (id) => document.getElementById(id);
const MAX_CHART_POINTS = 50;

const state = {
  mode: 'monitor',
  arming: 'disarmed',
  fault: 'none',
  lastSeen: 0,
  activeMove: null,
  transport: 'simulation',
  commissioned: null,
  deviceLock: false,
  lastTransport: 'simulation',
  csvAvailable: false,
  csvUrl: null,
};

const BADGES = {
  simulation: {
    label: 'SIMULATION ONLY',
    className: 'sim',
    aria: 'Transport: simulation only',
  },
  device_uncommissioned: {
    label: 'DEVICE · UNCOMMISSIONED',
    className: 'device-uncommissioned',
    aria: 'Transport: device, uncommissioned',
  },
  device_commissioned: {
    label: 'DEVICE · COMMISSIONED',
    className: 'device-commissioned',
    aria: 'Transport: device, commissioned',
  },
};

function fields(obj) {
  return Object.entries(obj)
    .filter(([, value]) => value !== undefined && value !== null)
    .map(([key, value]) => `${encodeURIComponent(key)}=${encodeURIComponent(value)}`)
    .join('&');
}

async function post(path, body) {
  const response = await fetch(path, {
    method: 'POST',
    credentials: 'same-origin',
    headers: {
      'Content-Type': 'application/x-www-form-urlencoded',
      'X-Requested-With': 'XMLHttpRequest',
    },
    body,
  });
  if (!response.ok) {
    const detail = await response.json().catch(() => ({}));
    throw new Error(detail.error || `HTTP ${response.status}`);
  }
  return response.json();
}

// Uncommissioned devices may not receive actuator commands. Safety commands
// (stop, emergency stop, release, fault recovery) always pass through.
function commandIsLocked(values) {
  if (!state.deviceLock) return false;
  const keys = Object.keys(values);
  const isSafetyStop = keys.length === 2 && keys.includes('movement')
    && keys.includes('pwm') && values.movement === 'stopped';
  if (isSafetyStop) return false;
  return keys.some((key) => ['mode', 'arm', 'disarm', 'startMission', 'movement', 'pwm', 'speed'].includes(key));
}

function command(values) {
  // Fault is telemetry, not a selectable command mode. Use monitor for
  // safety-only actions while latched so the parser never rejects them.
  const selectable = ['manual', 'autonomous', 'monitor'].includes(state.mode)
    ? state.mode
    : 'monitor';
  if (commandIsLocked(values)) {
    console.warn('actuator command blocked: device is uncommissioned');
    return Promise.resolve(null);
  }
  const payload = fields({ mode: selectable, ...values });
  return post('/api/command', payload).catch((error) => {
    console.warn('command rejected', error);
  });
}

function stopMovement() {
  state.activeMove = null;
  return command({ movement: 'stopped', pwm: 0 });
}

function setStatus(message, online) {
  const node = el('status');
  if (!node) return;
  text('status-text', message);
  node.classList.toggle('online', online);
  node.classList.toggle('offline', !online);
}

function text(id, value) {
  const node = el(id);
  if (node) node.textContent = value;
}

function inputValue(id, value) {
  const node = el(id);
  if (node && value !== undefined && value !== null && value !== '') node.value = String(value);
}

function validity(flag) {
  return flag ? 'valid' : 'INVALID';
}

function hint(id, message, level) {
  const node = el(id);
  if (!node) return;
  node.textContent = message;
  node.classList.remove('good', 'bad', 'warn');
  if (level) node.classList.add(level);
}

function configured(value) {
  return value === undefined || value === null || value === '' ? 'not configured' : String(value);
}

function withUnit(value, unit) {
  return typeof value === 'number' ? `${value} ${unit}` : configured(value);
}

function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, (char) => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;',
  }[char]));
}

function transportKind(data) {
  const value = data.transport;
  return value === 'device_uncommissioned' || value === 'device_commissioned'
    ? value
    : 'simulation';
}

function renderTransport(data) {
  const kind = transportKind(data);
  state.transport = kind;
  const badge = el('transport-badge');
  const config = BADGES[kind];
  if (badge.textContent !== config.label) badge.textContent = config.label;
  badge.className = `badge ${config.className}`;
  badge.setAttribute('aria-label', config.aria);

  const isDevice = kind !== 'simulation';
  state.commissioned = typeof data.commissioned === 'boolean'
    ? data.commissioned
    : kind === 'device_commissioned';
  state.deviceLock = isDevice && state.commissioned === false;

  el('actuator-lock').hidden = !state.deviceLock;
  text('notice-title', isDevice
    ? (state.commissioned ? 'Device connected.' : 'Device connected · uncommissioned.')
    : 'No rover is connected.');
  text('notice-body', isDevice
    ? ' Commands reach the rover over the same-origin device API. Actuators stay locked until commissioning is verified.'
    : ' Controls drive the compiled portable core through a local bridge. '
      + 'Physical GPIO, actuators and Wi-Fi credentials are not used.');
  setStatus(isDevice
    ? (state.commissioned ? 'Connected · device' : 'Connected · device · uncommissioned')
    : 'Connected · simulation', true);

  el('session-group').hidden = !isDevice;
  el('session-submit').hidden = !isDevice;
  el('provision-submit').hidden = !isDevice;
  el('time-submit').hidden = !isDevice;
  el('scenario').disabled = isDevice;
  el('apply-scenario').disabled = isDevice;
  hint('scenario-note', isDevice
    ? 'Fault injection is unavailable on the device transport.'
    : 'Fault injection is available only on the simulation transport.',
  isDevice ? 'warn' : null);

  if (state.lastTransport !== kind) {
    state.lastTransport = kind;
    probeCsv();
  }
}

function renderDiagnostics(data) {
  text('diag-fault', configured(data.fault));
  text('diag-actuator-error', configured(data.actuatorError ?? data.actuator_error));
  text('diag-last-rejected', configured(data.lastCommandRejected ?? data.last_command_rejected));

  const link = data.linkOk ?? data.link ?? data.heartbeatOk;
  hint('diag-link', link === undefined
    ? 'Link: monitored (same-origin)'
    : `Link: ${link ? 'ok' : 'LOST'}`,
  link === undefined ? null : (link ? 'good' : 'bad'));
  const age = state.lastSeen ? Math.max(0, Date.now() - state.lastSeen) : null;
  hint('diag-heartbeat', age === null
    ? 'Heartbeat: not configured'
    : `Heartbeat: ok · ${age} ms ago`, age === null ? null : 'good');

  text('diag-pump-runtime', withUnit(data.pumpRuntimeMs, 'ms'));
  text('diag-mission-elapsed', withUnit(data.missionElapsedMs, 'ms'));

  const wallValid = data.wallClockValid;
  hint('diag-clock', wallValid === undefined
    ? 'Wall clock: not configured'
    : (wallValid
      ? `Wall clock: valid · ${configured(data.wallClockEpochMs)} s`
      : 'Wall clock: INVALID'),
  wallValid === undefined ? null : (wallValid ? 'good' : 'bad'));
  text('diag-device-time', withUnit(data.deviceTimeMs, 'ms'));
  text('diag-commissioning', state.transport === 'simulation'
    ? 'Simulation only'
    : (state.commissioned ? 'Commissioned' : 'Uncommissioned'));

  const calibration = data.calibration || {};
  inputValue('cal-moisture', calibration.moistureOffset ?? calibration.moisture);
  inputValue('cal-temperature', calibration.temperatureOffset ?? calibration.temperature);
}

function renderSensors(data) {
  const rows = [
    ['Moisture', data.moisture],
    ['Temperature', data.temperature],
    ['Distance', data.distance],
    ['Battery', data.battery],
  ].map(([label, channel]) => {
    const value = channel.valid ? `${Number(channel.value).toFixed(1)} · ${validity(true)}` : validity(false);
    return `<li>${label}: ${escapeHtml(value)}</li>`;
  });

  const npk = data.npk;
  const npkValue = npk.valid
    ? `N ${npk.n} / P ${npk.p} / K ${npk.k} · ${validity(true)}`
    : validity(false);
  rows.push(`<li>NPK: ${escapeHtml(npkValue)}</li>`);
  el('sensors').innerHTML = rows.join('');
}

function clamp(value, low, high) {
  return Math.min(high, Math.max(low, value));
}

function chartPoints(history, key) {
  return history.map((item, index) => {
    const x = history.length === 1 ? 150 : (index / (history.length - 1)) * 300;
    let y;
    if (key === 'moisture') {
      const raw = typeof item.moisture === 'number' ? item.moisture : null;
      y = raw === null ? 87 : 84 - (clamp(raw, 0, 60) / 60) * 78;
    } else {
      const raw = Math.max(0, Number(item.samples) || 0);
      const peak = Math.max(1, ...history.map((entry) => Math.max(0, Number(entry.samples) || 0)));
      y = 84 - (clamp(raw, 0, peak) / peak) * 78;
    }
    return `${x.toFixed(1)},${y.toFixed(1)}`;
  }).join(' ');
}

function renderChart(history) {
  const points = history.slice(-MAX_CHART_POINTS);
  el('chart-moisture').setAttribute('points', chartPoints(points, 'moisture'));
  el('chart-samples').setAttribute('points', chartPoints(points, 'samples'));

  const moistures = points
    .map((item) => item.moisture)
    .filter((value) => typeof value === 'number' && Number.isFinite(value));
  const samples = points.map((item) => Number(item.samples) || 0);
  const summary = points.length
    ? `${points.length} samples shown (max ${MAX_CHART_POINTS}); moisture `
      + `${moistures.length ? `${Math.min(...moistures).toFixed(1)}-${Math.max(...moistures).toFixed(1)}%` : 'invalid'}, `
      + `sample count ${Math.min(...samples)}-${Math.max(...samples)}.`
    : 'No events yet';
  text('history-summary', summary);
  text('chart-desc', summary);
}

function renderHistory(history) {
  const body = el('history');
  const bounded = history.slice(-MAX_CHART_POINTS);
  if (!bounded.length) {
    body.innerHTML = '<tr><td colspan="6">No events yet</td></tr>';
    return;
  }
  body.innerHTML = bounded.reverse().map((item) => `
    <tr>
      <td>${escapeHtml((item.timeMs / 1000).toFixed(1))}s</td>
      <td>${escapeHtml(item.state)}</td>
      <td>${item.moisture === null ? 'invalid' : escapeHtml(Number(item.moisture).toFixed(1))}</td>
      <td>${escapeHtml(item.samples)}</td>
      <td>${item.pump ? 'ON' : 'OFF'}</td>
      <td>${escapeHtml(item.fault)}</td>
    </tr>`).join('');
}

function render(data) {
  state.mode = data.mode;
  state.arming = data.arming;
  state.fault = data.fault;
  state.lastSeen = Date.now();

  renderTransport(data);
  renderDiagnostics(data);
  text('mode', data.mode);
  text('arming', data.arming);
  text('auto-state', data.autoState);
  text('fault', data.fault);
  text('movement', data.movement);
  text('samples', data.samples);
  text('moisture', Number(data.moisture.value).toFixed(1));
  text('battery', Number(data.battery.value).toFixed(1));

  hint('moisture-valid', `Sensor validity: ${validity(data.moisture.valid)}`, data.moisture.valid ? 'good' : 'bad');
  hint('battery-valid', `Battery validity: ${validity(data.battery.valid)}`, data.battery.valid ? 'good' : 'bad');
  hint('obstacle', `Obstacle distance: ${Number(data.distance.value).toFixed(1)} cm`,
    data.distance.value < 25 ? 'warn' : 'good');
  hint('pump', `Pump: ${data.pump ? 'ON' : 'OFF'}`, data.pump ? 'warn' : null);
  const allSafe = data.confirmed.motorsStopped && data.confirmed.pumpOff && data.confirmed.probeRetracted;
  hint('confirmed', `Confirmed safe: ${allSafe ? 'yes' : 'NO'}`, allSafe ? 'good' : 'bad');
  hint('fault', `Fault: ${data.fault}`, data.fault === 'none' ? null : 'bad');

  renderSensors(data);
  const history = Array.isArray(data.history) ? data.history : [];
  renderHistory(history);
  renderChart(history);

  document.querySelectorAll('[data-mode]').forEach((button) => {
    button.setAttribute('aria-pressed', String(button.dataset.mode === data.mode));
    button.disabled = state.deviceLock;
  });

  const manualReady = data.mode === 'manual' && data.arming === 'armed' && data.fault === 'none';
  document.querySelectorAll('[data-move]').forEach((button) => {
    if (button.dataset.move !== 'stop') button.disabled = !manualReady || state.deviceLock;
  });
  el('arm').disabled = state.deviceLock;
  el('disarm').disabled = state.deviceLock;
  el('speed').disabled = state.deviceLock;
  el('start-mission').disabled = !(data.mode === 'autonomous' && data.arming === 'armed'
    && data.fault === 'none') || state.deviceLock;
}

async function probeCsv() {
  const button = el('export-csv');
  if (!button) return;
  state.csvAvailable = false;
  state.csvUrl = null;
  button.disabled = true;
  hint('csv-status', 'Checking CSV export…', null);

  let status = 0;
  try {
    // HttpOnly cookies are sent automatically; the dashboard never reads tokens.
    const response = await fetch('/api/history.csv', {
      credentials: 'same-origin',
      cache: 'no-store',
    });
    status = response.status;
    if (!response.ok) throw new Error(`HTTP ${status}`);
    const blob = await response.blob();
    state.csvUrl = URL.createObjectURL(blob);
    state.csvAvailable = true;
    button.disabled = false;
    hint('csv-status', 'CSV ready', 'good');
  } catch (error) {
    hint('csv-status', status === 401
      ? 'CSV export requires an authorized setup session.'
      : 'CSV export unavailable on this connection.', 'warn');
  }
}

async function poll() {
  try {
    const response = await fetch('/api/state', { cache: 'no-store' });
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    render(await response.json());
  } catch (error) {
    setStatus('Disconnected', false);
    hint('diag-heartbeat', 'Heartbeat: missed', 'bad');
    hint('diag-link', 'Link: LOST', 'bad');
    if (state.activeMove) stopMovement();
  }
}

async function setupPost(path, body, successMessage) {
  try {
    await post(path, body);
    hint('setup-status', successMessage, 'good');
    return true;
  } catch (error) {
    const detail = String(error.message || 'request failed').slice(0, 120);
    if (/404|not found/i.test(detail)) {
      hint('setup-status', 'Setup endpoint is not available on this connection.', 'warn');
    } else if (/401|unauthorized/i.test(detail)) {
      hint('setup-status', 'Setup requires an authorized session; reconnect with a setup key.', 'warn');
    } else {
      // Do not echo server text: it could contain setup material.
      hint('setup-status', 'Setup request rejected. Check the device connection.', 'bad');
    }
    return false;
  }
}

function wireControls() {
  document.querySelectorAll('[data-mode]').forEach((button) => {
    button.addEventListener('click', () => command({ mode: button.dataset.mode, movement: 'stopped', pwm: 0 }));
  });

  el('arm').addEventListener('click', () => command({ arm: 1 }));
  el('disarm').addEventListener('click', () => { stopMovement(); command({ disarm: 1 }); });
  el('start-mission').addEventListener('click', () => command({ startMission: 1 }));
  el('estop').addEventListener('click', () => { stopMovement(); command({ estop: 1 }); });
  el('release').addEventListener('click', () => command({ release: 1 }));
  el('recover').addEventListener('click', () => command({ recover: 1 }));

  const speed = el('speed');
  speed.addEventListener('input', () => text('speed-value', speed.value));

  document.querySelectorAll('[data-move]').forEach((button) => {
    const movement = button.dataset.move;
    const engage = (event) => {
      event.preventDefault();
      if (button.disabled) return;
      state.activeMove = movement;
      command({ movement, pwm: movement === 'stop' ? 0 : Number(speed.value) });
    };
    const release = () => {
      if (state.activeMove) stopMovement();
    };
    button.addEventListener('pointerdown', engage);
    button.addEventListener('pointerup', release);
    button.addEventListener('pointercancel', release);
    button.addEventListener('pointerleave', release);
    button.addEventListener('keydown', (event) => {
      if (event.key === 'Enter' || event.key === ' ') engage(event);
    });
    button.addEventListener('keyup', (event) => {
      if (event.key === 'Enter' || event.key === ' ') release();
    });
  });

  document.addEventListener('visibilitychange', () => {
    if (document.hidden && state.activeMove) stopMovement();
  });
  window.addEventListener('blur', () => {
    if (state.activeMove) stopMovement();
  });

  el('apply-scenario').addEventListener('click', () => {
    post('/api/scenario', fields({ name: el('scenario').value })).catch((error) => {
      console.warn('scenario rejected', error);
    });
  });

  el('export-csv').addEventListener('click', () => {
    if (!state.csvAvailable || !state.csvUrl) {
      hint('csv-status', 'CSV export unavailable on this connection.', 'warn');
      return;
    }
    const anchor = document.createElement('a');
    anchor.href = state.csvUrl;
    anchor.download = 'agrirover-history.csv';
    document.body.appendChild(anchor);
    anchor.click();
    anchor.remove();
    setTimeout(() => URL.revokeObjectURL(state.csvUrl), 10000);
  });

  el('session-submit').addEventListener('click', async () => {
    const key = el('session-key').value.trim();
    if (!/^[0-9a-fA-F]{32}$/.test(key)) {
      hint('setup-status', 'Enter the 32-character setup key from Serial.', 'warn');
      return;
    }
    const accepted = await setupPost('/api/session', fields({ key }),
      'Setup session authorized.');
    if (accepted) {
      el('session-key').value = '';
      probeCsv();
    }
  });

  el('provision-submit').addEventListener('click', async () => {
    const ssid = el('provision-ssid').value.trim();
    const password = el('provision-password').value;
    if (!ssid || ssid.length > 32 || !password) {
      hint('setup-status', 'Enter an SSID and password before applying.', 'warn');
      return;
    }
    const accepted = await setupPost('/api/provision', fields({ ssid, password }),
      'Wi-Fi settings submitted.');
    if (accepted) el('provision-password').value = '';
  });

  el('time-submit').addEventListener('click', () => {
    const raw = el('time-epoch').value.trim();
    const seconds = Number(raw);
    if (!raw || !Number.isFinite(seconds) || seconds <= 0 || seconds > 4102444800) {
      hint('setup-status', 'Enter a wall-clock value in epoch seconds.', 'warn');
      return;
    }
    setupPost('/api/time', fields({ epochMs: seconds }), 'Wall clock submitted.');
  });
}

document.addEventListener('DOMContentLoaded', () => {
  wireControls();
  probeCsv();
  poll();
  setInterval(poll, 300);
  setInterval(() => post('/api/heartbeat', '').catch(() => {}), 500);
});
