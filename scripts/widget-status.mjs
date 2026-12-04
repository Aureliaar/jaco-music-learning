// The Court's DAW widget status (its `tick`, lib/widgets.js): is Folio open, and is its server answering?
// Prints one JSON line { text, tone } and exits; bounded (a tasklist call and a 1 s port probe).
import { execFile } from 'node:child_process';
import net from 'node:net';

const open = () => new Promise((res) => execFile('tasklist', ['/FI', 'IMAGENAME eq Folio.exe', '/FO', 'CSV', '/NH'],
  { windowsHide: true, timeout: 5000 }, (e, out) => res(!e && /"Folio\.exe"/i.test(out))));
const serving = () => new Promise((res) => {
  const s = net.connect({ host: '127.0.0.1', port: 4173 });
  const end = (ok) => { s.destroy(); res(ok); };
  s.setTimeout(1000, () => end(false)); s.once('connect', () => end(true)); s.once('error', () => end(false));
});

const [win, srv] = await Promise.all([open(), serving()]);
const state = win ? (srv ? { text: 'open', tone: 'ok' } : { text: 'open · server down', tone: 'warn' })
  : { text: 'closed', tone: 'idle' };
console.log(JSON.stringify(state));
