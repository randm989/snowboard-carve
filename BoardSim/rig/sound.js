// Plays core/SoundFeel.h, loops that follow the ride and hits, and core/Ambience.h, the mountain around it. Any loop can be swapped for a
// file from your own computer, to try a recording or a generated sound in the ride.
import glide from '../../Sound/glide.wav'; import hold from '../../Sound/hold.wav'; import scrub from '../../Sound/scrub.wav';
import slipping from '../../Sound/slipping.wav'; import biting from '../../Sound/biting.wav'; import hard from '../../Sound/hard.wav';
import powder from '../../Sound/powder.wav'; import wind from '../../Sound/wind.wav'; import caught from '../../Sound/caught.wav';
import landed from '../../Sound/landed.wav'; import puffed from '../../Sound/puffed.wav'; import clapped from '../../Sound/clapped.wav';
import washed from '../../Sound/washed.wav'; import thrown from '../../Sound/thrown.wav'; import slammed from '../../Sound/slammed.wav';
import crumpled from '../../Sound/crumpled.wav'; import knocked from '../../Sound/knocked.wav';
import dragging from '../../Sound/dragging.wav'; import sinking from '../../Sound/sinking.wav'; import sweeping from '../../Sound/sweeping.wav';
import rush from '../../Sound/rush.wav';
import crossed from '../../Sound/crossed.wav'; import patted from '../../Sound/patted.wav'; import knelt from '../../Sound/knelt.wav'; import setdown from '../../Sound/setdown.wav';
import breeze from '../../Sound/breeze.wav'; import pines from '../../Sound/pines.wav'; import lift from '../../Sound/lift.wav';
import rumble from '../../Sound/rumble.wav'; import creak from '../../Sound/creak.wav'; import peck from '../../Sound/peck.wav';
import bell from '../../Sound/bell.wav'; import clack from '../../Sound/clack.wav'; import pluck from '../../Sound/pluck.wav';
import sift from '../../Sound/sift.wav'; import tumbled from '../../Sound/tumbled.wav'; import thumped from '../../Sound/thumped.wav'; import passing from '../../Sound/passing.wav';
import recorded from 'voices';
import flutter from '../../Sound/flutter.wav'; import flump from '../../Sound/flump.wav'; import call from '../../Sound/call.wav';

// In the order of SoundFeel::Loop. `gain` balances the loops against each other.
const LOOPS = [
  { name: 'Gliding', url: glide, gain: 0.9, board: true }, { name: 'Holding an edge', url: hold, gain: 1.2, board: true },
  { name: 'Scrubbing', url: scrub, gain: 1.2, board: true }, { name: 'Edge slipping', url: slipping, gain: 1, board: true, warns: true },
  { name: 'Edge biting', url: biting, gain: 1, board: true, warns: true }, { name: 'Ice and metal', url: hard, gain: 1, board: true },
  { name: 'Wind', url: wind, gain: 0.42, air: true }, { name: 'Deep snow', url: powder, gain: 1, board: true },
  { name: 'Body sliding', url: dragging, gain: 0.9 }, { name: 'Sinking in', url: sinking, gain: 0.8 }, { name: 'Tail swinging', url: sweeping, gain: 0.7 }, { name: 'Wind at speed', url: rush, gain: 0.3, air: true }];
// In the order of SoundFeel::Hit, Life::Sound, Ambience::Bed and Ambience::Voice.
const HITS = [caught, landed, puffed, clapped, washed, thrown, slammed, crumpled, knocked, crossed, patted, knelt, setdown], LIFE = [flutter, flump, call];
const BEDS = [breeze, pines, lift], VOICES = [rumble, creak, peck, bell, clack, pluck, sift, tumbled, thumped], PASSERS = 3;
const $ = id => document.getElementById(id);
let ctx, master, hits = [], small = [], voices = [], beds = [], near = [], said = [], stopped = 0, dull, loudness = 0.8;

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

let starting, ready = false;
function start() {
  starting ??= (async () => {
    ctx = new AudioContext(); master = ctx.createGain();
    const limiter = ctx.createDynamicsCompressor(); // stops a crash on top of everything else from distorting
    Object.assign(limiter.threshold, { value: -6 }); Object.assign(limiter.ratio, { value: 12 });
    master.connect(limiter).connect(ctx.destination);
    hits = await Promise.all(HITS.map(decode)); small = await Promise.all(LIFE.map(decode)); voices = await Promise.all(VOICES.map(decode));
    await Promise.all(LOOPS.map(async l => { l.made = await decode(l.url); l.out = ctx.createGain(); l.out.gain.value = 0; l.out.connect(master); play(l, l.made, 1); }));
    dull = new BiquadFilterNode(ctx, { type: 'lowpass', frequency: 16000, Q: 0 }); dull.connect(master);  // snow all round takes the top off
    const other = await decode(passing);
    near = Array.from({ length: PASSERS }, (_, i) => {
      const source = new AudioBufferSourceNode(ctx, { buffer: other, loop: true }), out = new GainNode(ctx, { gain: 0 }), side = ctx.createStereoPanner(), far = new BiquadFilterNode(ctx, { type: 'lowpass', Q: 0 });
      source.connect(out).connect(far).connect(side).connect(master); source.start(0, i * 1.3); return { source, out, side, far };
    });
    beds = await Promise.all(BEDS.map(async url => {
      const source = ctx.createBufferSource(), out = ctx.createGain(), side = ctx.createStereoPanner();
      Object.assign(source, { buffer: await decode(url), loop: true }); out.gain.value = 0; source.connect(out).connect(side).connect(dull); source.start();
      return { out, side };
    }));
    volume(loudness); ready = true;
  })();
  starting.catch(e => { $('quiet').textContent = 'The sound could not start: ' + e.message; });
  ctx?.resume();
  return starting;
}
// Browsers allow sound only after a key or click. A gamepad does not count.
for (const e of ['keydown', 'pointerdown']) addEventListener(e, start);
// A hidden page draws no frames, so nothing would turn the loops down.
document.addEventListener('visibilitychange', () => { if (document.hidden) ctx?.suspend(); else ctx?.resume(); });
export function volume(v) { loudness = v; if (master) master.gain.setTargetAtTime(v, ctx.currentTime, 0.02); }

const rows = LOOPS.map(l => {
  const row = document.createElement('div'); row.className = 'sound' + (l.warns ? ' warns' : '');
  row.innerHTML = '<span></span><div class="bar"><b></b></div><button>Hear</button><button>Swap</button><input type="file" accept="audio/*" hidden>';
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

// `v` is what the page read from SoundFeel: a level for each loop, then the pitch of the board and of the wind, then each hit.
// `beside` is a loudness for each sound in LIFE.
export function hear(v, beside = []) {
  $('quiet').hidden = (ready && ctx.state === 'running') || location.hash.includes('manual');
  const now = performance.now(), solo = LOOPS.some(l => l.until > now);
  LOOPS.forEach((l, i) => {
    const level = solo ? (l.until > now ? 0.8 : 0) : v[i];
    rows[i].style.width = level * 100 + '%';
    if (!l.source) return;
    l.out.gain.setTargetAtTime(level * l.gain * l.trim, ctx.currentTime, 0.015);
    l.source.playbackRate.setTargetAtTime(solo ? 1 : l.board ? v[LOOPS.length] : l.air ? v[LOOPS.length + 1] : 1, ctx.currentTime, 0.03);
  });
  const strike = (buffer, size, speed = 1) => {
    if (!size) return;
    const s = ctx.createBufferSource(), g = ctx.createGain(); s.buffer = buffer; s.playbackRate.value = speed; g.gain.value = size; s.connect(g).connect(master); s.start();
  };
  // Tracks, hands and knees come several in a row, and no two sound the same.
  if (!solo) { hits.forEach((buffer, i) => strike(buffer, v[LOOPS.length + 2 + i], i < 9 ? 1 : 0.92 + 0.16 * Math.random())); small.forEach((buffer, i) => strike(buffer, beside[i])); }
}

// `v` is what the page read from Ambience: a loudness for each bed, the side the lift is on, where the
// top is cut off, then loudness, side, speed and cut for each rider nearby, a count, and for each voice: which, loudness, side and speed.
export function around(v, share = 1) {
  if (!beds.length) return;
  beds.forEach((b, i) => b.out.gain.setTargetAtTime(v[i] * share, ctx.currentTime, 0.03));
  beds[2].side.pan.setTargetAtTime(v[3], ctx.currentTime, 0.1);
  const t = ctx.currentTime, first = 5 + PASSERS * 4;
  dull.frequency.setTargetAtTime(v[4], t, 0.1);
  near.forEach((n, i) => {
    const [loud, side, speed, cut] = v.subarray(5 + i * 4, 9 + i * 4);
    n.out.gain.setTargetAtTime(loud * share, t, 0.03); n.side.pan.setTargetAtTime(side, t, 0.05); n.source.playbackRate.setTargetAtTime(speed, t, 0.1); n.far.frequency.setTargetAtTime(cut, t, 0.1);
  });
  for (let i = 0; i < v[first]; i++) {
    const [which, loud, side, speed] = v.subarray(first + 1 + i * 4, first + 5 + i * 4), s = ctx.createBufferSource(), g = ctx.createGain(), p = ctx.createStereoPanner();
    s.buffer = voices[which]; s.playbackRate.value = speed; g.gain.value = loud * share; p.pan.value = side; s.connect(g).connect(p).connect(dull); s.start();
  }
}

// `v` is what the page read from core/Voices.h: how often everybody was stopped, then for each voice at once a number that goes up with
// every line, which recording, loudness, side, speed and cut. `nameOf` gives the name of a recording.
export function speak(v, nameOf, share = 1) {
  const t = ctx?.currentTime, hush = v[0] !== stopped; stopped = v[0];
  for (let i = 0; 1 + i * 6 < v.length; i++) {
    const [serial, clip, loud, side, speed, cut] = v.subarray(1 + i * 6, 7 + i * 6), s = said[i] ??= { serial: 0 };
    if (s.out && (hush || serial !== s.serial)) { s.out.gain.setTargetAtTime(0, t, 0.03); s.source?.stop(t + 0.15); s.out = null; }
    if (serial !== s.serial) {
      s.serial = serial;
      const file = !hush && ready && recorded[nameOf(clip)];
      if (file) {
        const out = s.out = new GainNode(ctx, { gain: loud * share }), far = s.far = new BiquadFilterNode(ctx, { type: 'lowpass', Q: 0, frequency: cut }), pan = s.pan = new StereoPannerNode(ctx, { pan: side });
        out.connect(far).connect(pan).connect(master); s.source = null;
        decode(',' + file).then(buffer => { if (s.out !== out) return; s.source = new AudioBufferSourceNode(ctx, { buffer, playbackRate: speed }); s.source.connect(out); s.source.start(); });
      }
    }
    if (!s.out) continue;
    s.out.gain.setTargetAtTime(loud * share, t, 0.05); s.pan.pan.setTargetAtTime(side, t, 0.1); s.far.frequency.setTargetAtTime(cut, t, 0.1);
  }
}
