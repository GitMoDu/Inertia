'use strict';

function calculateRate(referenceMs, rawMicros) {
  if (!Number.isFinite(referenceMs) || !Number.isFinite(rawMicros) || referenceMs <= 0 || rawMicros <= 0) throw new Error('Invalid measurement.');
  const rate = Math.round((referenceMs * 1000 / rawMicros - 1) * 1000000000);
  if (!Number.isSafeInteger(rate) || rate <= -1000000000 || rate >= 1000000000) throw new Error('Rate outside supported range.');
  return rate;
}
if (typeof module !== 'undefined') module.exports = { calculateRate };

if (typeof document !== 'undefined') {
  const ui = Object.fromEntries(['connect', 'disconnect', 'status', 'source', 'duration', 'rate', 'measure', 'verify', 'result', 'log'].map(id => [id, document.getElementById(id)]));
  let port = null, reader = null, writer = null, pending = null, busy = false, closing = false;
  let buffer = '', readTask = null, activeSource = '';
  function log(text) { ui.log.textContent = (ui.log.textContent + text + '\n').slice(-12000); }
  function buttons() {
	ui.connect.disabled = !!port || busy || closing;
	ui.disconnect.disabled = !port || closing;
	ui.measure.disabled = !port || !activeSource || busy || closing;
	ui.verify.disabled = !port || !activeSource || busy || closing;
	ui.source.disabled = !port || !ui.source.options.length || busy || closing;
	ui.duration.disabled = busy; ui.rate.disabled = busy;
  }
  function fail(message) {
	if (pending) { const operation = pending; pending = null; clearTimeout(operation.timer); operation.reject(new Error(message)); }
  }
  function finish(value) {
	const operation = pending; pending = null; clearTimeout(operation.timer); operation.resolve(value);
  }
  function onLine(line, time) {
	log('< ' + line);
	if (line === 'SOURCES' || line.startsWith('SOURCES ')) {
	  const names = line.split(' ').slice(1);
	  if (names.some(name => !/^[A-Za-z][A-Za-z0-9]*$/.test(name)) || new Set(names).size !== names.length) { fail('Malformed source list.'); return; }
	  ui.source.replaceChildren(...names.map(name => new Option(name, name)));
	  if (pending && pending.kind === 'hello') pending.sources = names;
	  buttons(); return;
	}
	if (line.startsWith('ERROR ')) { activeSource = ''; ui.source.value = ''; buttons(); fail(line); return; }
	if (!pending) return;
	if (pending.kind === 'hello' || pending.kind === 'select') {
	  const match = /^READY ([1-9]\d*) ([1-9]\d*) ([A-Za-z][A-Za-z0-9]*)$/.exec(line);
	  if (match) {
		const names = Array.from(ui.source.options, option => option.value);
		if (!names.includes(match[3]) || (pending.kind === 'hello' && !pending.sources)) { fail('Board source discovery missing or inconsistent.'); return; }
		if (pending.kind === 'select' && match[3] !== pending.source) { fail('Board selected the wrong source.'); return; }
		activeSource = match[3]; ui.source.value = activeSource; finish(line);
	  }
	  return;
	}
	if (line === 'BEGIN') {
	  if (pending.start !== undefined) { fail('Unexpected BEGIN.'); return; }
	  pending.start = time;
	} else if (line === 'END') {
	  if (pending.start === undefined || pending.end !== undefined) { fail('Unexpected END.'); return; }
	  pending.end = time;
	} else if (line.startsWith('DATA ')) {
	  const match = /^DATA (\d+) (\d+)$/.exec(line);
	  if (!match || pending.end === undefined || pending.end <= pending.start) { fail('Malformed measurement.'); return; }
	  const raw = Number(match[1]), adjusted = Number(match[2]);
	  if (raw < pending.duration * 1000000 || raw > 4294967295 || adjusted > 4294967295) { fail('Measurement outside expected range.'); return; }
	  finish({ raw, adjusted, reference: pending.end - pending.start });
	}
  }
  async function readLoop(activePort) {
	const decoder = new TextDecoder();
	try {
	  reader = activePort.readable.getReader();
	  while (port === activePort && !closing) {
		const result = await reader.read();
		if (result.done) break;
		const time = performance.now();
		buffer += decoder.decode(result.value, { stream: true });
		let end;
		while ((end = buffer.indexOf('\n')) >= 0) {
		  if (end > 1024) throw new Error('Serial line too long.');
		  const line = buffer.slice(0, end).replace(/\r$/, ''); buffer = buffer.slice(end + 1); onLine(line, time);
		}
		if (buffer.length > 1024) throw new Error('Serial line too long.');
	  }
	} catch (error) { if (!closing) log('ERROR ' + error.message); }
	finally {
	  if (reader) { reader.releaseLock(); reader = null; }
	  fail('Serial connection closed.');
	  if (port === activePort && !closing) setTimeout(() => { if (port === activePort) disconnect(); }, 0);
	}
  }
  function wait(kind, timeout, duration) {
	if (pending) throw new Error('Operation already in progress.');
	return new Promise((resolve, reject) => { pending = { kind, resolve, reject, duration, timer: setTimeout(() => fail('Board response timed out.'), timeout) }; });
  }
  async function send(text) { log('> ' + text); await writer.write(new TextEncoder().encode(text + '\n')); }
  async function disconnect() {
	if (closing) return;
	closing = true; fail('Disconnected.'); buttons();
	try {
	  if (reader) await reader.cancel();
	  if (readTask) await readTask;
	  readTask = null;
	  if (writer) { writer.releaseLock(); writer = null; }
	  if (port) await port.close();
	} catch (error) { log('ERROR disconnect: ' + error.message); }
	port = null; buffer = ''; activeSource = ''; ui.source.replaceChildren(); closing = false; ui.status.textContent = 'Disconnected'; buttons();
  }
  ui.connect.onclick = async () => {
	busy = true; buttons();
	try {
	  if (!navigator.serial) throw new Error('Web Serial is unavailable in this browser or context.');
	  port = await navigator.serial.requestPort(); await port.open({ baudRate: 115200 });
	  writer = port.writable.getWriter(); readTask = readLoop(port);
	  await new Promise(resolve => setTimeout(resolve, 2000));
	  const response = wait('hello', 5000); response.catch(() => {});
	  await send('HELLO'); ui.status.textContent = await response;
	  ui.rate.value = 0; ui.result.textContent = 'No measurement yet for ' + activeSource + '.';
	} catch (error) { log('ERROR ' + error.message); await disconnect(); }
	finally { busy = false; buttons(); }
  };
  ui.disconnect.onclick = disconnect;
  ui.source.onchange = async () => {
    const source = ui.source.value;
    busy = true; activeSource = ''; buttons();
    try {
      const response = wait('select', 5000); response.catch(() => {}); pending.source = source;
      await send(`SELECT ${source}`); ui.status.textContent = await response;
      ui.rate.value = 0; ui.result.textContent = 'No measurement yet for ' + source + '.';
    } catch (error) { fail(error.message); ui.status.textContent = 'Source selection failed'; log('ERROR ' + error.message); }
    finally { busy = false; buttons(); }
  };
  async function run(verify) {
	const duration = Number(ui.duration.value), rate = verify ? Number(ui.rate.value) : 0;
	if (!activeSource) { log('ERROR select an available source first.'); return; }
	if (!Number.isInteger(duration) || duration < 30 || duration > 1800 || !Number.isInteger(rate) || rate <= -1000000000 || rate >= 1000000000) { log('ERROR invalid duration or rate.'); return; }
	busy = true; buttons(); ui.result.textContent = 'Measuring...';
	try {
	  const response = wait('run', (duration * 2 + 30) * 1000, duration); response.catch(() => {});
	  await send(`RUN ${duration} ${rate}`);
	  const result = await response;
	  const candidate = calculateRate(result.reference, result.raw);
	  if (!verify) ui.rate.value = candidate;
	  const error = result.adjusted / 1000 - result.reference;
	  ui.result.textContent = `${activeSource}: Reference ${result.reference.toFixed(3)} ms; raw ${(result.raw / 1000).toFixed(3)} ms; adjusted ${(result.adjusted / 1000).toFixed(3)} ms; adjusted error ${error.toFixed(3)} ms. Candidate rate: ${candidate} ppb.`;
	} catch (error) { fail(error.message); ui.result.textContent = 'Measurement failed: ' + error.message; log('ERROR ' + error.message); }
	finally { busy = false; buttons(); }
  }
  ui.measure.onclick = () => run(false);
  ui.verify.onclick = () => run(true);
}
