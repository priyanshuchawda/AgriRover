'use strict';

const el = (id) => document.getElementById(id);
const state = {
  mode: 'monitor',
  arming: 'disarmed',
  fault: 'none',
  lastSeen: 0,
  activeMove: null,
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

function command(values) {
  // Fault is telemetry, not a selectable command mode. Use monitor for
  // safety-only actions while latched so the parser never rejects them.
  const selectable = ['manual', 'autonomous', 'monitor'].includes(state.mode)
    ? state.mode
    : 'monitor';
  const payload = fields({ mode: selectable, ...values });
  return post('/api/command', payload).catch((error) => {
    console.warn('command rejected', error);
  });
}

function stopMovement() {
  state.activeMove = null;
  return command({ movement: 'stopped', pwm: 0 });
}

function setStatus(text, online) {
  const node = el('status');
  node.textContent = text;
  node.classList.toggle('online', online);
  node.classList.toggle('offline', !online);
}

function text(id, value) {
  const node = el(id);
  if (node) node.textContent = value;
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

function escapeHtml(value) {
  return String(value).replace(/[&<>"']/g, (char) => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;',
  }[char]));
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

function renderHistory(history) {
  const body = el('history');
  if (!history.length) {
    body.innerHTML = '<tr><td colspan="6">No events yet</td></tr>';
    return;
  }
  body.innerHTML = history.slice().reverse().map((item) => `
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

  setStatus('Connected · simulation', true);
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
  renderHistory(data.history || []);

  document.querySelectorAll('[data-mode]').forEach((button) => {
    button.setAttribute('aria-pressed', String(button.dataset.mode === data.mode));
  });

  const manualReady = data.mode === 'manual' && data.arming === 'armed' && data.fault === 'none';
  document.querySelectorAll('[data-move]').forEach((button) => {
    if (button.dataset.move !== 'stop') button.disabled = !manualReady;
  });
  el('start-mission').disabled = !(data.mode === 'autonomous' && data.arming === 'armed' && data.fault === 'none');
}

async function poll() {
  try {
    const response = await fetch('/api/state', { cache: 'no-store' });
    if (!response.ok) throw new Error(`HTTP ${response.status}`);
    render(await response.json());
  } catch (error) {
    setStatus('Disconnected', false);
    if (Date.now() - state.lastSeen > 2000 && state.activeMove) stopMovement();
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

  el('apply-scenario').addEventListener('click', () => {
    post('/api/scenario', fields({ name: el('scenario').value })).catch((error) => {
      console.warn('scenario rejected', error);
    });
  });
}

document.addEventListener('DOMContentLoaded', () => {
  wireControls();
  poll();
  setInterval(poll, 300);
  setInterval(() => post('/api/heartbeat', '').catch(() => {}), 500);
});
