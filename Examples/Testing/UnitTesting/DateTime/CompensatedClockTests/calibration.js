'use strict';

// The board starts timing just after its BEGIN transmission and stops just
// before END; host receipt timestamps include unmeasured endpoint latency.
function calculateCandidate(baseline, frames) {
  if (baseline.raw <= 0 || frames.raw <= 0 || frames.frames <= 0) {
	throw new Error('Invalid run: raw duration and frame count must be positive.');
  }
  const scale = baseline.reference / baseline.raw;
  const ppm = Math.round((scale - 1) * 1000000);
  const missedUs = (frames.reference - frames.raw * scale) * 1000 / frames.frames;
  if (!Number.isFinite(missedUs) || ppm <= -1000000 || ppm > 1000000 || missedUs < 0 || missedUs > 1000000) {
	throw new Error('Measurements produced an out-of-range or negative candidate. Repeat longer runs; do not apply it.');
  }
  return { ppm, offset: Math.round(missedUs), measuredOffset: missedUs };
}

if (typeof module !== 'undefined') module.exports = { calculateCandidate };

if (typeof document !== 'undefined') {
  const byId = id => document.getElementById(id);
  const ui = Object.fromEntries(['connect', 'disconnect', 'status', 'duration', 'interval', 'baseline', 'frames', 'verify', 'ppm', 'offset', 'candidate', 'progress', 'progressBar', 'timing', 'useRate', 'results', 'log', 'export'].map(id => [id, byId(id)]));
  let port = null, reader = null, writer = null, ready = false, running = false, pending = null;
  let readTask = null, disconnectTask = null, connecting = false, connectionGeneration = 0;
  let baseline = null, frameRun = null, baselineConfig = null, board = null, progressTimer = null;
  const results = [];
  let buffer = '';

  function log(message) {
	ui.log.textContent = (ui.log.textContent + message + '\n').slice(-16384);
	ui.log.scrollTop = ui.log.scrollHeight;
  }
  function updateButtons() {
	ui.connect.disabled = !!port || running || connecting || !!disconnectTask;
	ui.disconnect.disabled = (!port && !connecting) || !!disconnectTask;
	ui.baseline.disabled = !ready || running;
	ui.frames.disabled = !ready || running || !baseline;
	ui.verify.disabled = !ready || running || !frameRun;
	for (const id of ['duration', 'interval', 'ppm', 'offset', 'useRate']) ui[id].disabled = running;
  }
  function updateProgress() {
	if (!pending || pending.kind !== 'run' || pending.start === undefined || pending.end !== undefined) return;
	const elapsed = Math.max(0, performance.now() - pending.start);
	const raw = pending.progressRaw || 0;
	const percent = 100 * raw / pending.config.duration;
	ui.progressBar.value = percent;
	const eta = raw > 0 ? Math.max(0, elapsed * (pending.config.duration - raw) / raw) : null;
	ui.timing.textContent = `Elapsed: ${(elapsed / 1000).toFixed(1)} s; board progress: ${percent.toFixed(1)}% (${(raw / 1000).toFixed(1)} s / ${(pending.config.duration / 1000).toFixed(0)} s); `
	  + (eta === null ? 'waiting for first progress report.' : `estimated remaining: ${(eta / 1000).toFixed(1)} s (estimate; reports every ~5 board seconds).`);
  }
  function rejectPending(message) {
	if (!pending) return;
	const operation = pending;
	pending = null;
	clearTimeout(operation.timer);
	operation.reject(new Error(message));
  }
  function finishPending(value) {
	const operation = pending;
	pending = null;
	clearTimeout(operation.timer);
	operation.resolve(value);
  }
  function parseLine(line, timestamp, wall) {
	log('< ' + line);
	if (!pending) return;
	if (line.startsWith('ERROR ')) { rejectPending(line); return; }
	if (pending.kind === 'hello' && /^READY \d+ [01] \d+ [A-Z0-9_]+ \d+ \d+$/.test(line)) {
	  const parts = line.split(' ');
	  const failures = Number(parts[1]), transport = Number(parts[2]), frequency = Number(parts[3]);
	  const ledCount = Number(parts[5]), pin = Number(parts[6]);
	  if (failures !== 0 || transport !== 1 || frequency <= 0 || ledCount <= 0) rejectPending('Board self-tests or LED transport failed.');
	  else finishPending({ frequency, driver: parts[4], ledCount, pin });
	  return;
	}
	if (pending.kind !== 'run') return;
	if (line === 'BEGIN') {
	  if (pending.start !== undefined) { rejectPending('Duplicate BEGIN marker.'); return; }
	  pending.start = timestamp;
	  pending.wallStart = wall;
	  updateProgress();
	} else if (line.startsWith('TICK ')) {
	  const match = /^TICK (\d+) (\d+)$/.exec(line);
	  if (!match || pending.start === undefined || pending.end !== undefined) { rejectPending('Unexpected progress report.'); return; }
	  const raw = Number(match[1]), frames = Number(match[2]);
	  if (raw <= (pending.progressRaw || 0) || raw >= pending.config.duration || frames < (pending.progressFrames || 0) || (pending.config.mode === 0 && frames !== 0)) { rejectPending('Invalid progress report.'); return; }
	  pending.progressRaw = raw;
	  pending.progressFrames = frames;
	  updateProgress();
	} else if (line === 'END') {
	  if (pending.start === undefined || pending.end !== undefined) { rejectPending('Unexpected END marker.'); return; }
	  pending.end = timestamp;
	  pending.wallEnd = wall;
	  ui.progressBar.value = 100;
	  ui.timing.textContent = `Measurement ended after ${((timestamp - pending.start) / 1000).toFixed(1)} s; waiting for results.`;
	} else if (line.startsWith('DATA ')) {
	  if (pending.end === undefined) { rejectPending('DATA arrived without both markers.'); return; }
	  const parts = line.split(' ');
	  if (parts.length !== 9 || parts.slice(1).some(value => !/^-?\d+$/.test(value))) { rejectPending('Malformed DATA response.'); return; }
	  const [mode, duration, interval, ppm, offset, raw, adjusted, frames] = parts.slice(1).map(Number);
	  const expected = pending.config;
		if (mode !== expected.mode || duration !== expected.duration || interval !== expected.interval || ppm !== expected.ppm || offset !== expected.offset || raw < duration || pending.end <= pending.start || (mode === 0 && frames !== 0) || (mode === 1 && frames === 0)) {
		rejectPending('DATA response does not match the requested run.'); return;
	  }
	  finishPending({ mode, duration, interval, ppm, offset, raw, adjusted, frames,
		reference: pending.end - pending.start, wall: pending.wallEnd - pending.wallStart });
	}
  }
  async function readLoop(connectedPort) {
	const decoder = new TextDecoder();
	let activeReader = null;
	try {
	  activeReader = connectedPort.readable.getReader();
	  reader = activeReader;
	  while (port === connectedPort && !disconnectTask) {
		const { value, done } = await activeReader.read();
		if (done) break;
		const time = performance.now(), wall = Date.now();
		buffer += decoder.decode(value, { stream: true });
		let end;
		while ((end = buffer.indexOf('\n')) >= 0) {
		  if (end > 1024) throw new Error('Serial line exceeds 1024 characters.');
		  const line = buffer.slice(0, end).replace(/\r$/, '');
		  buffer = buffer.slice(end + 1);
		  parseLine(line, time, wall);
		}
		if (buffer.length > 1024) throw new Error('Serial line exceeds 1024 characters.');
	  }
	} catch (error) {
	  if (!disconnectTask) handleError(new Error('Serial read failed: ' + error.message));
	} finally {
	  if (activeReader) activeReader.releaseLock();
	  reader = null;
	  ready = false;
	  rejectPending('Serial connection closed.');
	  updateButtons();
	}
  }
  function waitFor(kind, timeout, config) {
	if (pending) throw new Error('Another operation is in progress.');
	return new Promise((resolve, reject) => {
	  pending = { kind, resolve, reject, config, timer: setTimeout(() => rejectPending('Timed out waiting for board response.'), timeout) };
	});
  }
  async function send(text) {
	log('> ' + text);
	await writer.write(new TextEncoder().encode(text + '\n'));
  }
  function disconnect() {
	if (disconnectTask) return disconnectTask;
	++connectionGeneration;
	ready = false;
	rejectPending('Disconnected; measurement cancelled.');
	clearInterval(progressTimer);
	progressTimer = null;
	baseline = null; frameRun = null; baselineConfig = null;
	ui.progressBar.value = 0;
	ui.timing.textContent = 'No run in progress.';
	ui.status.textContent = 'Disconnecting...';
	disconnectTask = Promise.resolve().then(async () => {
	  try {
		if (reader) {
		  try { await reader.cancel(); }
		  catch (error) { handleError(new Error('Serial reader cancellation failed: ' + error.message)); }
		}
		// Cancellation finishes the read loop; wait until it releases the port's read lock.
		if (readTask) await readTask;
		if (writer) { writer.releaseLock(); writer = null; }
		if (port) { await port.close(); port = null; }
		ui.status.textContent = 'Disconnected';
	  } catch (error) {
		ui.status.textContent = 'Disconnect failed; retry Disconnect.';
		throw error;
	  } finally {
		readTask = null;
		buffer = '';
		disconnectTask = null;
		updateButtons();
	  }
	});
	updateButtons();
	return disconnectTask;
  }
  async function connect() {
	if (connecting || port || disconnectTask) return;
	if (!('serial' in navigator)) throw new Error('Web Serial is unavailable. Use Chrome or Edge in a secure context.');
	connecting = true;
	const generation = ++connectionGeneration;
	updateButtons();
	try {
	  const selectedPort = await navigator.serial.requestPort();
	  if (generation !== connectionGeneration) return;
	  await selectedPort.open({ baudRate: 115200 });
	  port = selectedPort;
	  if (generation !== connectionGeneration) { await disconnect(); return; }
	  writer = port.writable.getWriter();
	  readTask = readLoop(port);
	  readTask.then(() => {
		if (port === selectedPort && !disconnectTask) {
		  log('Serial input closed. Reconnect before starting another run.');
		  disconnect().catch(handleError);
		}
	  }).catch(handleError);
	  ui.status.textContent = 'Waiting for board startup...';
	  updateButtons();
	  await new Promise(resolve => setTimeout(resolve, 2500));
	  if (generation !== connectionGeneration) return;
	  const response = waitFor('hello', 5000);
	  try {
		const [, configuration] = await Promise.all([send('HELLO'), response]);
		board = configuration;
	  } catch (error) { rejectPending(error.message); throw error; }
	  if (generation !== connectionGeneration) return;
	  ready = true;
	  ui.status.textContent = `Connected; self-tests passed; ${board.frequency} Hz; ${board.driver}; ${board.ledCount} LEDs; output pin ${board.pin}`;
	  log('Check the board, driver, LED count and output pin before starting.');
	} finally {
	  connecting = false;
	  updateButtons();
	}
  }
  function integer(id, min, max) {
	const text = ui[id].value;
	const value = Number(text);
	if (text.trim() === '' || !Number.isInteger(value) || value < min || value > max) throw new Error(id + ' must be an integer from ' + min + ' to ' + max + '.');
	return value;
  }
  function addResult(name, result) {
	const row = document.createElement('tr');
	const error = result.adjusted - result.reference;
	for (const value of [name, result.reference.toFixed(1), result.raw, result.adjusted, result.frames, error.toFixed(1) + ' ms (' + (100 * error / result.reference).toFixed(3) + '%)']) {
	  const cell = document.createElement('td'); cell.textContent = String(value); row.appendChild(cell);
	}
	ui.results.appendChild(row);
	results.push({ name, ...board, ...result, wallMismatch: Math.abs(result.wall - result.reference) > 1000 });
	ui.export.disabled = false;
	if (Math.abs(result.wall - result.reference) > 1000) log('WARNING: wall and monotonic clocks differ by more than 1 second; sleep or clock changes may invalidate this run.');
  }
  function showCandidate() {
	const candidate = calculateCandidate(baseline, frameRun);
	ui.ppm.value = ui.useRate.checked ? candidate.ppm : 0;
	ui.offset.value = candidate.offset;
	ui.candidate.textContent = `Measured baseline: ${candidate.ppm} ppm; applied rate: ${ui.ppm.value} ppm; missed time: ${candidate.offset} us per push (unrounded ${candidate.measuredOffset.toFixed(2)}). Repeat and compare runs before use.`;
  }
  async function run(kind) {
	if (!ready || running || disconnectTask) throw new Error('Connect and wait for the board before starting a measurement.');
	const duration = integer('duration', 60, 3600) * 1000;
	const interval = integer('interval', 1000, 1000000);
	const config = { mode: kind === 'baseline' ? 0 : 1, duration, interval,
	  ppm: kind === 'verify' ? integer('ppm', -999999, 1000000) : 0,
	  offset: kind === 'verify' ? integer('offset', 0, 1000000) : 0 };
	if (kind !== 'baseline' && (!baselineConfig || baselineConfig.duration !== duration || baselineConfig.interval !== interval)) throw new Error('Duration or interval changed; run a new baseline first.');
	if (kind === 'baseline') { baseline = null; baselineConfig = null; frameRun = null; }
	if (kind === 'frames') frameRun = null;
	running = true; updateButtons();
	ui.progressBar.value = 0;
	ui.timing.textContent = 'Waiting for the board to start...';
	ui.progress.textContent = 'Measurement in progress; progress reports arrive approximately every 5 board seconds.';
	ui.status.textContent = 'Running ' + kind + '; Disconnect cancels this measurement';
	try {
	  const response = waitFor('run', duration * 20 + 120000, config);
	  progressTimer = setInterval(updateProgress, 250);
	  const [, result] = await Promise.all([send(`RUN ${config.mode} ${duration} ${interval} ${config.ppm} ${config.offset}`), response]);
	  addResult(kind, result);
	  if (Math.abs(result.wall - result.reference) > 1000) throw new Error('Run rejected: wall and monotonic elapsed time differ; check for computer sleep or clock changes.');
	  if (kind === 'baseline') {
		baseline = result; baselineConfig = { duration, interval }; frameRun = null;
		ui.candidate.textContent = 'Baseline recorded. Run uncompensated pushes next.';
	  } else if (kind === 'frames') {
		calculateCandidate(baseline, result);
		frameRun = result;
		showCandidate();
	  }
	  ui.progress.textContent = kind === 'verify' ? 'Verification complete. Review error and repeat longer runs.' : 'Run complete.';
	} catch (error) {
	  rejectPending(error.message);
	  try { await disconnect(); } catch (closeError) { handleError(closeError); }
	  throw error;
	} finally {
	  clearInterval(progressTimer);
	  progressTimer = null;
	  running = false;
	  if (ready) ui.status.textContent = `Connected; ${board.driver}; ${board.ledCount} LEDs; output pin ${board.pin}; ${board.frequency} Hz`;
	  updateButtons();
	}
  }
  function handleError(error) { log('ERROR: ' + error.message); ui.progress.textContent = error.message; }
  ui.connect.addEventListener('click', () => connect().catch(async error => { handleError(error); try { await disconnect(); } catch (closeError) { handleError(closeError); } }));
  ui.disconnect.addEventListener('click', () => disconnect().catch(handleError));
  for (const kind of ['baseline', 'frames', 'verify']) ui[kind].addEventListener('click', () => run(kind).catch(handleError));
  ui.useRate.addEventListener('change', () => { if (baseline && frameRun) showCandidate(); });
  ui.export.addEventListener('click', () => {
    const fields = ['name', 'frequency', 'driver', 'ledCount', 'pin', 'mode', 'duration', 'interval', 'ppm', 'offset', 'raw', 'adjusted', 'frames', 'reference', 'wall', 'wallMismatch'];
    const csv = [fields.join(','), ...results.map(result => fields.map(field => result[field]).join(','))].join('\r\n') + '\r\n';
    const url = URL.createObjectURL(new Blob([csv], { type: 'text/csv' }));
    const link = document.createElement('a'); link.href = url; link.download = 'clock-calibration.csv'; link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  });
  updateButtons();
}
