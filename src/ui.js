const $ = (id) => document.getElementById(id);
const number = (value) => typeof value === 'number' && Number.isFinite(value);
const format = (value, digits = 0) => value.toLocaleString('en-US', { maximumFractionDigits: digits, minimumFractionDigits: digits });
const poses = ['orbit', 'limb', 'night', 'weather', 'surface'];
const poseLabels = { orbit: 'Orbital survey', limb: 'Atmospheric limb', night: 'Night-side survey', weather: 'Weather observation', surface: 'Surface exploration' };
const modeLabels = { natural: 'Natural color', plates: 'Tectonic plates', depth: 'Ocean bathymetry', climate: 'Climate field' };
const layerLegends = {
  natural: '',
  plates: '<strong>Plate boundaries</strong>Plate identity is shown in color. Boundary motion shapes uplift, rifts and ocean trenches.',
  depth: '<strong>Water depth</strong><div class="legend-scale depth"></div><div class="legend-labels"><span>Deep ocean</span><span>Coastal shelf</span></div>',
  climate: '<strong>Surface temperature</strong><div class="legend-scale climate"></div><div class="legend-labels"><span>Cold</span><span>Warm</span></div>',
};

function distance(value, forceKm = false) {
  if (!number(value)) return { value: '—', unit: 'km' };
  if (!forceKm && Math.abs(value) < 1) return { value: format(value * 1000, Math.abs(value) < .01 ? 1 : 0), unit: 'm' };
  return { value: format(value, Math.abs(value) < 10 ? 2 : Math.abs(value) < 100 ? 1 : 0), unit: 'km' };
}

/** Bind the viewer's controls. Distances are kilometres; lat/lon are radians. */
export function setupUI({ regenerate, setMode, setPose, setOption, descend, exportWorld, initialState = {} }) {
  const state = { seed: '1847', mode: 'natural', pose: 'orbit', animate: true, clouds: true, inhabited: true, quality: 'balanced', seaLevel: 0, sunAngle: 35, timeScale: 1, ...initialState };
  let busy = false;
  let lastMetrics = {};
  let interfaceHidden = false;

  function setError(message) {
    $('error-message').textContent = message instanceof Error ? message.message : String(message || 'An unexpected error occurred. Reload the page to try again.');
    $('error-status').hidden = false;
    setBusy(null);
  }

  async function invoke(callback, ...args) {
    if (typeof callback !== 'function') return;
    try { return await callback(...args); } catch (error) { setError(error); }
  }

  function closeDrawer(id) {
    $(id).hidden = true;
    if (id === 'reference-drawer') $('reference-button').setAttribute('aria-expanded', 'false');
  }

  function toggleDrawer(id) {
    const willOpen = $(id).hidden;
    ['reference-drawer', 'help-drawer'].forEach(closeDrawer);
    $(id).hidden = !willOpen;
    if (id === 'reference-drawer') $('reference-button').setAttribute('aria-expanded', String(willOpen));
    if (willOpen) $(id).querySelector('[data-close]')?.focus();
  }

  function selectMode(mode, notify = true) {
    if (!(mode in modeLabels)) return;
    state.mode = mode;
    document.querySelectorAll('[data-mode]').forEach((button) => button.setAttribute('aria-pressed', String(button.dataset.mode === mode)));
    $('mode-caption').textContent = modeLabels[mode];
    $('layer-legend').innerHTML = layerLegends[mode];
    $('layer-legend').hidden = mode === 'natural';
    if (notify) invoke(setMode, mode);
  }

  function selectPose(pose, notify = true) {
    if (!poses.includes(pose)) return;
    state.pose = pose;
    document.querySelectorAll('[data-pose]').forEach((button) => button.setAttribute('aria-pressed', String(button.dataset.pose === pose)));
    $('pose-caption').textContent = poseLabels[pose];
    if (notify) invoke(setPose, pose);
  }

  function setBusy(message) {
    busy = Boolean(message);
    $('loading-status').hidden = !busy;
    if (busy) {
      $('loading-message').textContent = typeof message === 'string' ? message : 'Generating a new world';
      $('loading-progress').removeAttribute('value');
      $('error-status').hidden = true;
    }
    $('generate-button').disabled = busy;
    $('descend-button').disabled = busy;
    $('world-seed').disabled = busy;
    $('export-button').disabled = busy || typeof exportWorld !== 'function';
    $('viewer').setAttribute('aria-busy', String(busy));
  }

  function update(metrics = {}) {
    lastMetrics = { ...lastMetrics, ...metrics };
    const m = lastMetrics;
    if (number(m.fps)) $('fps-readout').textContent = format(m.fps);
    if (number(m.frameMs)) $('frame-readout').textContent = format(m.frameMs, 1);
    if (metrics.seed !== undefined) {
      state.seed = String(metrics.seed);
      $('seed-readout').textContent = state.seed;
      $('seed-readout').title = state.seed;
      if (document.activeElement !== $('world-seed')) $('world-seed').value = state.seed;
    }
    if (number(m.altitude)) {
      const altitude = distance(m.altitude);
      $('altitude-value').textContent = altitude.value;
      $('altitude-unit').textContent = altitude.unit;
    }
    if (number(m.clearance)) {
      const clearance = distance(m.clearance);
      $('evidence-clearance').textContent = `${clearance.value} ${clearance.unit}`;
    }
    if (number(m.frameMs) || number(m.p95)) $('evidence-frame').textContent = `${number(m.frameMs) ? format(m.frameMs, 1) : '—'} / ${number(m.p95) ? format(m.p95, 1) : '—'} ms`;
    if (m.resolution) {
      const resolution = typeof m.resolution === 'string' ? m.resolution : Array.isArray(m.resolution) ? m.resolution.join(' × ') : `${m.resolution.width} × ${m.resolution.height}`;
      $('evidence-resolution').textContent = resolution;
    }
    const lat = number(m.latitudeDegrees) ? m.latitudeDegrees : number(m.lat) ? m.lat * 180 / Math.PI : null;
    const lon = number(m.longitudeDegrees) ? m.longitudeDegrees : number(m.lon) ? m.lon * 180 / Math.PI : null;
    if (number(lat) && number(lon)) $('coordinate-readout').textContent = `${format(Math.abs(lat), 2)}° ${lat < 0 ? 'S' : 'N'}  /  ${format(Math.abs(lon), 2)}° ${lon < 0 ? 'W' : 'E'}`;
    if (metrics.pose) selectPose(metrics.pose, false);
    if (metrics.mode) selectMode(metrics.mode, false);
    if (metrics.phase) {
      const descending = /descen|insert/i.test(String(metrics.phase));
      $('descend-label').textContent = descending ? 'Descending…' : 'Enter atmosphere';
      $('descend-button').disabled = busy || descending;
      if (descending) $('pose-caption').textContent = 'Atmospheric insertion';
    }
    if (number(metrics.progress) && busy) {
      $('loading-progress').max = 1;
      $('loading-progress').value = Math.max(0, Math.min(1, metrics.progress));
    }
    if (typeof metrics.verification === 'string') $('verification-status').textContent = metrics.verification;
    const options = metrics.options ?? metrics;
    document.querySelectorAll('[data-option]').forEach((input) => {
      const key = input.dataset.option;
      if (options[key] !== undefined && document.activeElement !== input) {
        state[key] = options[key];
        showOption(input, options[key]);
      }
    });
    if (typeof options.animate === 'boolean') {
      state.animate = options.animate;
      $('animate-button').setAttribute('aria-pressed', String(state.animate));
      $('animate-button').textContent = state.animate ? 'Pause weather' : 'Resume weather';
    }
  }

  function showOption(input, value) {
    if (input.type === 'checkbox') input.checked = Boolean(value);
    else input.value = input.dataset.option === 'seaLevel' ? value * 1000 : value;
    if (input.dataset.option === 'seaLevel') {
      const metres = Number(input.value);
      $('sea-level-value').textContent = `${metres > 0 ? '+' : ''}${format(metres)} m`;
      input.setAttribute('aria-valuetext', `${metres} metres`);
      document.querySelector('.field-label').textContent = metres === 0 ? 'Altitude above sea level' : 'Altitude above reference level';
    }
    if (input.dataset.option === 'sunAngle') {
      $('sun-angle-value').textContent = `${format(Number(input.value))}°`;
      input.setAttribute('aria-valuetext', `${input.value} degrees`);
    }
  }

  function setWorld(stats = {}) {
    const plateCount = stats.plateCount ?? stats.plates;
    if (number(plateCount)) $('plate-count').textContent = String(plateCount);
    const ocean = number(stats.oceanFraction) ? stats.oceanFraction * 100 : number(stats.oceanPercent) ? stats.oceanPercent : number(stats.oceanCoverage) ? stats.oceanCoverage * 100 : null;
    if (number(ocean)) $('ocean-fraction').textContent = `${format(ocean, 1)}%`;
    const min = stats.minElevation ?? stats.minElevationKm ?? stats.elevationMin;
    const max = stats.maxElevation ?? stats.maxElevationKm ?? stats.elevationMax;
    if (number(min) && number(max)) $('evidence-elevation').textContent = `${format(min, 1)} to ${format(max, 1)} km`;
    if (stats.seed !== undefined) update({ seed: stats.seed });
    setBusy(null);
  }

  function hideInterface(hidden) {
    interfaceHidden = hidden;
    $('interface').hidden = hidden;
    $('show-interface').hidden = !hidden;
    if (hidden) $('planet').focus({ preventScroll: true });
  }

  $('seed-form').addEventListener('submit', async (event) => {
    event.preventDefault();
    const seed = $('world-seed').value.trim();
    if (!seed || busy) { if (!seed) $('world-seed').focus(); return; }
    setBusy('Forming plates, oceans and climate');
    await invoke(regenerate, seed);
  });
  document.querySelectorAll('[data-mode]').forEach((button) => button.addEventListener('click', () => selectMode(button.dataset.mode)));
  document.querySelectorAll('[data-pose]').forEach((button) => button.addEventListener('click', () => selectPose(button.dataset.pose)));
  document.querySelectorAll('[data-option]').forEach((input) => {
    const key = input.dataset.option;
    showOption(input, state[key]);
    input.addEventListener(input.type === 'range' ? 'input' : 'change', () => {
      const value = input.type === 'checkbox' ? input.checked : key === 'seaLevel' ? Number(input.value) / 1000 : ['sunAngle', 'timeScale'].includes(key) ? Number(input.value) : input.value;
      state[key] = value;
      showOption(input, value);
      invoke(setOption, key, value);
    });
  });
  $('descend-button').addEventListener('click', () => invoke(descend));
  $('animate-button').addEventListener('click', () => {
    state.animate = !state.animate;
    $('animate-button').setAttribute('aria-pressed', String(state.animate));
    $('animate-button').textContent = state.animate ? 'Pause weather' : 'Resume weather';
    invoke(setOption, 'animate', state.animate);
  });
  $('animate-button').setAttribute('aria-pressed', String(state.animate));
  $('animate-button').textContent = state.animate ? 'Pause weather' : 'Resume weather';
  $('reference-button').addEventListener('click', () => toggleDrawer('reference-drawer'));
  $('help-button').addEventListener('click', () => toggleDrawer('help-drawer'));
  document.querySelectorAll('[data-close]').forEach((button) => button.addEventListener('click', () => {
    const drawer = button.dataset.close;
    closeDrawer(drawer);
    $(drawer === 'reference-drawer' ? 'reference-button' : 'help-button').focus();
  }));
  $('export-button').addEventListener('click', () => invoke(exportWorld));
  $('export-button').disabled = typeof exportWorld !== 'function';
  $('dismiss-error').addEventListener('click', () => { $('error-status').hidden = true; });
  $('show-interface').addEventListener('click', () => hideInterface(false));
  window.addEventListener('keydown', (event) => {
    if (event.altKey || event.ctrlKey || event.metaKey || (event.target instanceof Element && event.target.closest('input, select, textarea, [contenteditable="true"]'))) return;
    if (event.key.toLowerCase() === 'h') { event.preventDefault(); hideInterface(!interfaceHidden); }
    if (event.key === '?') { event.preventDefault(); if (interfaceHidden) hideInterface(false); toggleDrawer('help-drawer'); }
    if (/^[1-5]$/.test(event.key)) { event.preventDefault(); selectPose(poses[Number(event.key) - 1]); }
    if (event.key === 'Escape') {
      const referenceOpen = !$('reference-drawer').hidden;
      const helpOpen = !$('help-drawer').hidden;
      ['reference-drawer', 'help-drawer'].forEach(closeDrawer);
      if (referenceOpen || helpOpen) $(referenceOpen ? 'reference-button' : 'help-button').focus();
    }
  });
  const mobileViewport = matchMedia('(max-width: 600px)');
  if (mobileViewport.matches) $('world-panel').open = false;
  mobileViewport.addEventListener('change', ({ matches }) => {
    if (matches) $('world-panel').open = false;
  });
  selectMode(state.mode, false);
  selectPose(state.pose, false);
  update({ seed: state.seed });
  return { update, setBusy, setWorld, setError };
}
