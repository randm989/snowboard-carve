// Plays core/SoundFeel.h: loops that follow the ride, and hits. Any loop can be swapped for a
// file from your own computer, to try a recording or a generated sound in the ride.
import glide from '../../Sound/glide.wav'; import hold from '../../Sound/hold.wav'; import scrub from '../../Sound/scrub.wav';
import slipping from '../../Sound/slipping.wav'; import biting from '../../Sound/biting.wav'; import hard from '../../Sound/hard.wav';
import wind from '../../Sound/wind.wav'; import caught from '../../Sound/caught.wav'; import landed from '../../Sound/landed.wav'; import fell from '../../Sound/fell.wav';
import flutter from '../../Sound/flutter.wav'; import flump from '../../Sound/flump.wav'; import call from '../../Sound/call.wav';

// In the order of SoundFeel::Loop. `gain` balances the loops against each other.
const LOOPS = [
  { name: 'Gliding', url: glide, gain: 0.9, board: true }, { name: 'Holding an edge', url: hold, gain: 1.2, board: true },
  { name: 'Scrubbing', url: scrub, gain: 1.2, board: true }, { name: 'Edge slipping', url: slipping, gain: 1, board: true, warns: true },
  { name: 'Edge biting', url: biting, gain: 1, board: true, warns: true }, { name: 'Ice and metal', url: hard, gain: 1, board: true },
  { name: 'Wind', url: wind, gain: 0.35 }];
const HITS = [caught, landed, fell], LIFE = [flutter, flump, call]; // LIFE is in the order of Life::Sound
const $ = id => document.getElementById(id);
let ctx, master, hits = [], small = [];

const decode = async url => ctx.decodeAudioData(Uint8Array.from(atob(url.split(',')[1]), c => c.charCodeAt(0)).buffer);

// Blends the end of a file into its start, so any recording loops without a click.
function looped(b) {
  const fade = Math.floor(Math.min(0.25 * b.length, 0.5 * b.sampleRate)), n = b.length - fade, out = ctx.createBuffer(b.numberOfChannels, n, b.sampleRate);
  for (let c = 0; c < b.numberOfChannels; c++) {
    const from = b.getChannelData(c), to = out.getChannelData(c); to.set(from.subarray(0, n));
    for (let i = 0; i < fade; i++) { const t = i / fade; to[i] = from[i] * Math.sqrt(t) + from[n + i] * Math.sqrt(1 - t); }
  }
  return out;
}
// Brings someone else's file to the loudness of the one it replaces.
function match(b, like) {
  const rms = x => { let sum = 0; for (let c = 0; c < x.numberOfChannels; c++) for (const v of x.getChannelData(c)) sum += v * v; return Math.sqrt(sum / x.length / x.numberOfChannels); };
  return Math.min(8, rms(like) / Math.max(1e-4, rms(b)));
}
function play(l, buffer, trim) {
  l.source?.stop(); l.source = ctx.createBufferSource(); l.trim = trim;
  Object.assign(l.source, { buffer, loop: true }); l.source.connect(l.out); l.source.start();
}

let starting;
function start() {
  starting ??= (async () => {
    ctx = new AudioContext(); master = ctx.createGain();
    const limiter = ctx.createDynamicsCompressor(); // stops a crash on top of everything else from distorting
    Object.assign(limiter.threshold, { value: -6 }); Object.assign(limiter.ratio, { value: 12 });
    master.connect(limiter).connect(ctx.destination);
    hits = await Promise.all(HITS.map(decode)); small = await Promise.all(LIFE.map(decode));
    await Promise.all(LOOPS.map(async l => { l.made = await decode(l.url); l.out = ctx.createGain(); l.out.gain.value = 0; l.out.connect(master); play(l, l.made, 1); }));
    volume();
  })();
  ctx?.resume();
  return starting;
}
// Browsers allow sound only after a key or click. A gamepad does not count.
for (const e of ['keydown', 'pointerdown']) addEventListener(e, start);
function volume() { if (master) master.gain.setTargetAtTime($('mute').checked ? 0 : +$('volume').value, ctx.currentTime, 0.02); }

const rows = LOOPS.map(l => {
  const row = document.createElement('div'); row.className = 'sound' + (l.warns ? ' warns' : '');
  row.innerHTML = '<span></span><div class="bar st"><b></b></div><button>Hear</button><button>Swap</button><input type="file" accept="audio/*" hidden>';
  const [name, , hear, swap, file] = row.children; name.textContent = l.name;
  hear.onclick = async () => { hear.blur(); await start(); l.until = performance.now() + 2500; };
  swap.onclick = async () => {
    swap.blur();
    if (l.swapped) { l.swapped = false; swap.textContent = 'Swap'; play(l, l.made, 1); } else file.click();
  };
  file.onchange = async () => {
    const f = file.files[0]; file.value = ''; if (!f) return;
    await start();
    try {
      const b = looped(await ctx.decodeAudioData(await f.arrayBuffer()));
      play(l, b, match(b, l.made)); l.swapped = true; swap.textContent = 'Undo'; l.until = performance.now() + 2500; $('soundNote').textContent = l.name + ' now plays ' + f.name + '.';
    } catch { $('soundNote').textContent = 'This browser can\'t play ' + f.name + '.'; }
  };
  $('sounds').append(row);
  return row.querySelector('b');
});
$('volume').oninput = volume; $('mute').onchange = e => { volume(); e.target.blur(); };

// `v` is what the page read from SoundFeel: a level for each loop, then pitch, caught, landed, fell.
// `beside` is a loudness for each sound in LIFE.
export function hear(v, beside) {
  const now = performance.now(), solo = LOOPS.some(l => l.until > now);
  LOOPS.forEach((l, i) => {
    const level = solo ? (l.until > now ? 0.8 : 0) : v[i];
    rows[i].style.width = level * 100 + '%';
    if (!l.source) return;
    l.out.gain.setTargetAtTime(level * l.gain * l.trim, ctx.currentTime, 0.015);
    l.source.playbackRate.setTargetAtTime(solo || !l.board ? 1 : v[LOOPS.length], ctx.currentTime, 0.03);
  });
  const strike = (buffer, size) => {
    if (!size) return;
    const s = ctx.createBufferSource(), g = ctx.createGain(); s.buffer = buffer; g.gain.value = size; s.connect(g).connect(master); s.start();
  };
  if (!solo) { hits.forEach((buffer, i) => strike(buffer, v[LOOPS.length + 1 + i])); small.forEach((buffer, i) => strike(buffer, beside[i])); }
}
