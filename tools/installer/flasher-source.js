import {ESPLoader, Transport} from 'esptool-js';
import {md5} from 'js-md5';

const wait = ms => new Promise(done => setTimeout(done, ms));
const within = (promise, ms, message) => { let timer; return Promise.race([promise, new Promise((_, fail) => { timer = setTimeout(() => fail(new Error(message)), ms); })]).finally(() => clearTimeout(timer)); };

// The stock transport waits forever when a USB write or a close gets stuck. This one gives up and says so.
class SafeTransport extends Transport {
  trace(message) { this.traceLog = (this.traceLog + message + '\n').slice(-4000); }
  async write(data) {
    if (!this.device.writable) throw new Error('The USB connection dropped');
    const writer = this.device.writable.getWriter();
    try { await within(writer.write(this.slipWriter(data)), 5000, "Starbie isn't accepting data"); }
    catch (error) { writer.abort().catch(() => {}); throw error; }
    finally { writer.releaseLock(); }
  }
  async disconnect() {
    try { await within(Promise.resolve(this.reader && this.reader.cancel()), 1500, ''); } catch {}
    await wait(50);
    try { await within(this.device.close(), 2500, ''); return true; } catch { return false; }
  }
}

const isStarbie = port => port.getInfo().usbVendorId === 0x303a;
async function findPort() { return (await navigator.serial.getPorts()).find(isStarbie); }

async function open(port, mode, log) {
  const transport = new SafeTransport(port);
  const terminal = {clean() {}, writeLine: log, write: log};
  const loader = new ESPLoader({transport, baudrate: 115200, romBaudrate: 115200, terminal, debugLogging: false});
  try { await within(loader.main(mode), 25000, 'No answer from the board'); }
  catch (error) { await transport.disconnect(); throw error; }
  if (loader.chip.CHIP_NAME !== 'ESP32-C3') { await transport.disconnect(); throw Object.assign(new Error('This is a ' + loader.chip.CHIP_NAME + ', not the ESP32-C3 that Starbie uses'), {final: true}); }
  return {transport, loader};
}

/** files: [{data: Uint8Array, address}]. ui: {step(text), progress(0..100), log(text), help(on)} */
export async function install(files, ui) {
  let port = await findPort();
  if (!port) port = await navigator.serial.requestPort({filters: [{usbVendorId: 0x303a}]});
  const total = files.reduce((sum, file) => sum + file.data.length, 0);
  let modes = ['default_reset', 'no_reset', 'default_reset'], busy = false, writeFails = 0;
  for (;;) {
    let session;
    for (const mode of modes) {
      ui.step('Connecting to Starbie…'); ui.log('Connecting (' + mode + ')');
      try { session = await open(port, mode, ui.log); break; }
      catch (error) {
        ui.log('Could not connect: ' + error.message);
        if (error.final) throw error;
        busy = /open|already/i.test(error.message);
        await wait(800); port = await findPort() || port;   // Windows can hand out a new port after a reset.
      }
    }
    if (session) {
      try {
        ui.help(false); ui.step('Installing… keep this tab open'); ui.progress(0);
        let heard = Date.now(), finished = files.map(() => 0), guard;
        const stalled = new Promise((_, fail) => { guard = setInterval(() => { if (Date.now() - heard > 45000) fail(new Error('The install stopped moving')); }, 1000); });
        try {
          await Promise.race([stalled, session.loader.writeFlash({
            fileArray: files, flashSize: 'keep', flashMode: 'keep', flashFreq: 'keep', eraseAll: false, compress: true,
            calculateMD5Hash: image => md5(image),
            reportProgress(index, written, size) { heard = Date.now(); finished[index] = written / size * files[index].data.length; ui.progress(finished.reduce((a, b) => a + b) / total * 100); }
          })]);
        } finally { clearInterval(guard); }
        ui.log('Every file was read back and matches');
        try { await within((async () => { await session.transport.setRTS(true); await wait(100); await session.loader.after(); })(), 4000, ''); } catch {}
        await session.transport.disconnect();
        return;
      } catch (error) {
        ui.log('Install interrupted: ' + error.message); await session.transport.disconnect();
        if (++writeFails >= 3) throw new Error('It keeps stopping (' + error.message + '). Try another USB cable or port');
        ui.step('That stopped halfway. Starting again…'); await wait(1000); port = await findPort() || port; continue;
      }
    }
    // Couldn't get through: have the person restart the board in install mode, and carry on by itself once it's back.
    ui.help(true, busy); ui.step('Waiting for you to plug Starbie back in…');
    port = await new Promise(done => navigator.serial.addEventListener('connect', function back(event) {
      const found = event.target && event.target.getInfo ? event.target : event.port;
      if (found && !isStarbie(found)) return;
      navigator.serial.removeEventListener('connect', back); done(found);
    }));
    ui.log('Starbie was plugged in'); ui.step('Found it! Connecting…'); await wait(1500);
    port = await findPort() || port; modes = ['no_reset', 'default_reset', 'no_reset'];
  }
}
