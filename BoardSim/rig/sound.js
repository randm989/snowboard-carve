// Plays core/SoundFeel.h, loops that follow the ride and hits, and core/Ambience.h, the mountain around it. Any loop can be swapped for a
// file from your own computer, to try a recording or a generated sound in the ride.
import glide from '../../Sound/glide.wav'; import hold from '../../Sound/hold.wav'; import scrub from '../../Sound/scrub.wav';
import slipping from '../../Sound/slipping.wav'; import biting from '../../Sound/biting.wav'; import hard from '../../Sound/hard.wav';
import swish from '../../Sound/swish.wav'; import wind from '../../Sound/wind.wav'; import caught from '../../Sound/caught.wav';
import landed from '../../Sound/landed.wav'; import puffed from '../../Sound/puffed.wav'; import clapped from '../../Sound/clapped.wav';
import washed from '../../Sound/washed.wav'; import thrown from '../../Sound/thrown.wav'; import slammed from '../../Sound/slammed.wav';
import crumpled from '../../Sound/crumpled.wav'; import knocked from '../../Sound/knocked.wav';
import dragging from '../../Sound/dragging.wav'; import sinking from '../../Sound/sinking.wav'; import sweeping from '../../Sound/sweeping.wav';
import rush from '../../Sound/rush.wav';
import skim from '../../Sound/skim.wav'; import slice from '../../Sound/slice.wav'; import waxed from '../../Sound/waxed.wav'; import whet from '../../Sound/whet.wav'; import grind from '../../Sound/grind.wav'; import weight from '../../Sound/weight.wav'; import plumped from '../../Sound/plumped.wav';
import crossed from '../../Sound/crossed.wav'; import patted from '../../Sound/patted.wav'; import knelt from '../../Sound/knelt.wav'; import setdown from '../../Sound/setdown.wav';
import breeze from '../../Sound/breeze.wav'; import pines from '../../Sound/pines.wav'; import lift from '../../Sound/lift.wav';
import rumble from '../../Sound/rumble.wav'; import blast from '../../Sound/blast.wav'; import creak from '../../Sound/creak.wav'; import peck from '../../Sound/peck.wav';
import bell from '../../Sound/bell.wav'; import clack from '../../Sound/clack.wav';
import sift from '../../Sound/sift.wav'; import tumbled from '../../Sound/tumbled.wav'; import thumped from '../../Sound/thumped.wav'; import passing from '../../Sound/passing.wav'; import engine from '../../Sound/engine.wav'; import treads from '../../Sound/treads.wav';
import recorded from 'voices'; import tunes from 'tunes';
import blip from '../../Sound/blip.wav';
import quake from '../../Sound/quake.wav'; import hum from '../../Sound/hum.wav'; import boom from '../../Sound/boom.wav';
import snapped from '../../Sound/snapped.wav'; import flutter from '../../Sound/flutter.wav'; import flump from '../../Sound/flump.wav'; import call from '../../Sound/call.wav';

// In the order of SoundFeel::Loop. `gain` balances the loops against each other.
const LOOPS = [
  { name: 'Gliding', url: glide, gain: 0.9, board: true }, { name: 'Holding an edge', url: hold, gain: 1.2, board: true },
  { name: 'Scrubbing', url: scrub, gain: 1.2, board: true }, { name: 'Edge slipping', url: slipping, gain: 1, board: true, warns: true },
  { name: 'Edge biting', url: biting, gain: 1, board: true, warns: true }, { name: 'Wood and rock', url: hard, gain: 1, board: true },
  { name: 'Wind', url: wind, gain: 0.42, air: true }, { name: 'Deep snow', url: swish, gain: 1, board: true },
  { name: 'Body sliding', url: dragging, gain: 0.9 }, { name: 'Sinking in', url: sinking, gain: 0.8 }, { name: 'Tail swinging', url: sweeping, gain: 0.7 }, { name: 'Wind at speed', url: rush, gain: 0.3, air: true },
  { name: 'Flat on ice', url: skim, gain: 1, board: true }, { name: 'Edge on ice', url: slice, gain: 1, cuts: true }, { name: 'Flat on metal', url: waxed, gain: 1, board: true },
  { name: 'Edge on metal', url: whet, gain: 1, cuts: true }, { name: 'Hard edge on metal', url: grind, gain: 1, cuts: true }, { name: 'Weight after a pump', url: weight, gain: 1 }];
// In the order of SoundFeel::Hit, Life::Sound, Ambience::Bed and Ambience::Voice.
const HITS = [caught, landed, puffed, clapped, washed, thrown, slammed, crumpled, knocked, crossed, patted, knelt, setdown, plumped], LIFE = [flutter, flump, call, blast, snapped];
const BEDS = [breeze, pines, lift, quake, hum], VOICES = [rumble, creak, peck, bell, clack, sift, tumbled, thumped, boom], PASSERS = [passing, passing, passing, engine, treads]; // the last two are the snowcats
const $ = id => document.getElementById(id);
let ctx, master, space, halls, echoes, hits = [], small = [], voices = [], beds = [], near = [], said = [], stopped = 0, dull, spoken, loudness = 0.8;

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

// The answer of the place, as in SpaceEffect in core/Space.h. Whatever is connected to `space` as well as to `master` rings in
// a tunnel and comes back off the walls of a ravine.
const FROM_OTHER = 0.38, DULLNESS = 2300, RUMBLE = 110, LONGEST = 2.5, OTHERS = 0.8;
function surround() {
  const part = hz => 1 - Math.exp(-2 * Math.PI * hz / ctx.sampleRate), low = part(RUMBLE), dim = part(DULLNESS);
  space = new GainNode(ctx, { channelCount: 1, channelCountMode: 'explicit' });
  const into = new IIRFilterNode(ctx, { feedforward: [1 - low, low - 1], feedback: [1, low - 1] }); space.connect(into);
  halls = [0, 1, 2].map(() => { const hall = new ConvolverNode(ctx, { disableNormalization: true }), out = new GainNode(ctx, { gain: 0 }); into.connect(hall).connect(out).connect(master); return { hall, out }; });
  echoes = [0, 1].map(() => {
    const late = new DelayNode(ctx, { maxDelayTime: 1, delayTime: 0.3 }), dull = new IIRFilterNode(ctx, { feedforward: [dim], feedback: [1, dim - 1] }), out = new GainNode(ctx, { gain: 0 }), side = ctx.createStereoPanner(), on = new GainNode(ctx, { gain: FROM_OTHER });
    into.connect(late).connect(dull).connect(out).connect(side).connect(master); dull.connect(on); return { late, out, side, on };
  });
  echoes[0].on.connect(echoes[1].late); echoes[1].on.connect(echoes[0].late);
}
// `v` is what the page read from Space: a loudness for each room; loudness, delay and side for each echo; how much of each loop and hit goes in.
// `clicked(room, rate)` gives what a room answers to one click, the left ear's samples and then the right's.
let into = [];
export function answer(v, clicked) {
  if (!halls) return;
  const t = ctx.currentTime;
  halls.forEach(({ hall, out }, i) => {
    if (!hall.buffer) {
      const n = Math.floor(LONGEST * ctx.sampleRate), b = ctx.createBuffer(2, n, ctx.sampleRate), all = clicked(i, ctx.sampleRate, 2 * n);
      b.copyToChannel(all.subarray(0, n), 0); b.copyToChannel(all.subarray(n), 1); hall.buffer = b;
    }
    out.gain.setTargetAtTime(v[i], t, 0.02);
  });
  echoes.forEach((e, i) => { const [loud, delay, side] = v.subarray(3 + i * 3, 6 + i * 3); e.out.gain.setTargetAtTime(loud, t, 0.02); e.late.delayTime.setTargetAtTime(delay, t, 0.02); e.side.pan.value = side; });
  into = v.slice(9);
  LOOPS.forEach((l, i) => l.send?.gain.setTargetAtTime(into[i], t, 0.02));
}

let starting, ready = false;
function start() {
  starting ??= (async () => {
    ctx = new AudioContext(); master = ctx.createGain();
    const limiter = ctx.createDynamicsCompressor(); // stops a crash on top of everything else from distorting
    Object.assign(limiter.threshold, { value: -6 }); Object.assign(limiter.ratio, { value: 12 });
    master.connect(limiter).connect(ctx.destination);
    surround();
    hits = await Promise.all(HITS.map(decode)); small = await Promise.all(LIFE.map(decode)); voices = await Promise.all(VOICES.map(decode)); spoken = await decode(blip);
    await Promise.all(LOOPS.map(async l => { l.made = await decode(l.url); l.out = ctx.createGain(); l.out.gain.value = 0; l.out.connect(master); l.send = new GainNode(ctx, { gain: 0 }); l.out.connect(l.send).connect(space); play(l, l.made, 1); }));
    dull = new BiquadFilterNode(ctx, { type: 'lowpass', frequency: 16000, Q: 0 }); dull.connect(master);  // snow all round takes the top off
    const others = new GainNode(ctx, { gain: OTHERS }); others.connect(space);
    near = await Promise.all(PASSERS.map(async (url, i) => {
      const source = new AudioBufferSourceNode(ctx, { buffer: await decode(url), loop: true }), out = new GainNode(ctx, { gain: 0 }), side = ctx.createStereoPanner(), far = new BiquadFilterNode(ctx, { type: 'lowpass', Q: 0 });
      source.connect(out).connect(far).connect(side).connect(master); side.connect(others); source.start(0, i * 1.3); return { source, out, side, far };
    }));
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

// `v` is what the page read from SoundFeel: a level for each loop, then the pitch of the board, of the wind and of an edge on something hard, then each hit.
// `beside` is a loudness for each sound in LIFE.
export function hear(v, beside = []) {
  $('quiet').hidden = (ready && ctx.state === 'running') || location.hash.includes('manual');
  const now = performance.now(), solo = LOOPS.some(l => l.until > now);
  LOOPS.forEach((l, i) => {
    const level = solo ? (l.until > now ? 0.8 : 0) : v[i];
    rows[i].style.width = level * 100 + '%';
    if (!l.source) return;
    l.out.gain.setTargetAtTime(level * l.gain * l.trim, ctx.currentTime, 0.015);
    l.source.playbackRate.setTargetAtTime(solo ? 1 : l.board ? v[LOOPS.length] : l.air ? v[LOOPS.length + 1] : l.cuts ? v[LOOPS.length + 2] : 1, ctx.currentTime, 0.03);
  });
  const strike = (buffer, size, speed = 1, share = OTHERS) => {
    if (!size) return;
    const s = ctx.createBufferSource(), g = ctx.createGain(); s.buffer = buffer; s.playbackRate.value = speed; g.gain.value = size; s.connect(g).connect(master); g.connect(new GainNode(ctx, { gain: share })).connect(space); s.start();
  };
  // Tracks, hands and knees come several in a row, and no two sound the same. Nor do two crashes.
  if (!solo) { hits.forEach((buffer, i) => strike(buffer, v[LOOPS.length + 3 + i], i < 8 ? 1 : 0.92 + 0.16 * Math.random(), into[LOOPS.length + i] ?? 0)); small.forEach((buffer, i) => strike(buffer, beside[i])); }
}

// `v` is what the page read from Ambience: a loudness for each bed, the side the lift is on, where the
// top is cut off, then loudness, side, speed and cut for each rider nearby, the snowcats' engines and their tracks, a count, and for each voice: which, loudness, side and speed.
export function around(v, share = 1) {
  if (!beds.length) return;
  beds.forEach((b, i) => b.out.gain.setTargetAtTime(v[i] * share, ctx.currentTime, 0.03));
  beds[2].side.pan.setTargetAtTime(v[BEDS.length], ctx.currentTime, 0.1);
  const t = ctx.currentTime, from = BEDS.length + 2, first = from + PASSERS.length * 4;
  dull.frequency.setTargetAtTime(v[BEDS.length + 1], t, 0.1);
  near.forEach((n, i) => {
    const [loud, side, speed, cut] = v.subarray(from + i * 4, from + 4 + i * 4);
    n.out.gain.setTargetAtTime(loud * share, t, 0.03); n.side.pan.setTargetAtTime(side, t, 0.05); n.source.playbackRate.setTargetAtTime(speed, t, 0.1); n.far.frequency.setTargetAtTime(cut, t, 0.1);
  });
  for (let i = 0; i < v[first]; i++) {
    const [which, loud, side, speed] = v.subarray(first + 1 + i * 4, first + 5 + i * 4), s = ctx.createBufferSource(), g = ctx.createGain(), p = ctx.createStereoPanner();
    s.buffer = voices[which]; s.playbackRate.value = speed; g.gain.value = loud * share; p.pan.value = side; s.connect(g).connect(p).connect(dull); p.connect(new GainNode(ctx, { gain: OTHERS })).connect(space); s.start();
  }
}

// `v` is what the page read from core/Music.h: which tune, a number that goes up with each one, and how loud. `nameOf` gives its file.
let tune = { serial: 0 };
export function music(v, nameOf, share = 1) {
  if (!ready) return;
  const [which, serial, loud] = v, t = ctx.currentTime;
  if (which < 0 || serial !== tune.serial) { tune.out?.gain.setTargetAtTime(0, t, 0.05); tune.source?.stop(t + 0.3); tune.source = tune.out = null; }
  if (which >= 0 && serial !== tune.serial) {
    tune.serial = serial;
    const file = tunes[nameOf(which)];
    if (file) {
      const out = tune.out = new GainNode(ctx, { gain: 0 }); out.connect(master);
      decode(',' + file).then(buffer => { if (tune.out !== out) return; tune.source = new AudioBufferSourceNode(ctx, { buffer, loop: true }); tune.source.connect(out); tune.source.start(); });
    }
  }
  tune.out?.gain.setTargetAtTime(loud * share, t, 0.05);
}

// One letter of somebody's words in a scene.
export function letter(pitch, share = 1) {
  if (!spoken) return;
  const s = new AudioBufferSourceNode(ctx, { buffer: spoken, playbackRate: pitch }); s.connect(new GainNode(ctx, { gain: 0.7 * share })).connect(master); s.start();
}

// Somebody's words in a scene: `nameOf` gives the recording to be heard once `serial` has changed, or nothing.
const told = { serial: 0 };
export function tell(serial, nameOf, share = 1) {
  const t = ctx?.currentTime;
  if (serial !== told.serial) {
    told.serial = serial;
    if (told.out) { told.out.gain.setTargetAtTime(0, t, 0.03); told.source?.stop(t + 0.15); told.out = null; }
    const file = ready && recorded[nameOf()];
    if (file) {
      const out = told.out = new GainNode(ctx, { gain: share }); out.connect(master); told.source = null;
      decode(',' + file).then(buffer => { if (told.out !== out) return; told.source = new AudioBufferSourceNode(ctx, { buffer }); told.source.connect(out); told.source.start(); });
    }
  }
  told.out?.gain.setTargetAtTime(share, t, 0.05);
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
        out.connect(far).connect(pan).connect(master); pan.connect(space); s.source = null;
        decode(',' + file).then(buffer => { if (s.out !== out) return; s.source = new AudioBufferSourceNode(ctx, { buffer, playbackRate: speed }); s.source.connect(out); s.source.start(); });
      }
    }
    if (!s.out) continue;
    s.out.gain.setTargetAtTime(loud * share, t, 0.05); s.pan.pan.setTargetAtTime(side, t, 0.1); s.far.frequency.setTargetAtTime(cut, t, 0.1);
  }
}
