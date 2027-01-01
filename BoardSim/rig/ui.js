// The menus and the HUD: core/GameUi.h decides and lays out everything. This passes it the keys,
// the gamepad and the mouse, and draws its triangles over the picture in a canvas of their own.
import atlasUrl from '../../Look/ui.png';
import paintings from 'paintings';
import scenes from 'scenes';
import levels from 'levels';

const SAVED = 'snowboard-carve', FLOATS = 8; // x, y, u, v, r, g, b, a

// Unreal's names for keys, from the browser's.
const NAMES = { Space: 'SpaceBar', Backspace: 'BackSpace', Minus: 'Hyphen', Equal: 'Equals', Backquote: 'Tilde', NumpadEnter: 'Enter', NumpadAdd: 'Add', NumpadSubtract: 'Subtract', NumpadMultiply: 'Multiply', NumpadDivide: 'Divide', NumpadDecimal: 'Decimal' };
const DIGITS = ['Zero', 'One', 'Two', 'Three', 'Four', 'Five', 'Six', 'Seven', 'Eight', 'Nine'];
const SAME = /^(Escape|Enter|Tab|CapsLock|Delete|Insert|Home|End|PageUp|PageDown|Comma|Period|Slash|Backslash|Semicolon|Quote|F\d+)$/;
export function keyName(code) {
  let m;
  if (NAMES[code]) return NAMES[code];
  if (SAME.test(code)) return code;
  if ((m = /^Key(.)$/.exec(code) ?? /^Arrow(.+)$/.exec(code))) return m[1];
  if ((m = /^(Digit|Numpad)(\d)$/.exec(code))) return (m[1] === 'Digit' ? '' : 'NumPad') + DIGITS[m[2]];
  if ((m = /^(Shift|Control|Alt|Bracket)(Left|Right)$/.exec(code))) return m[2] + m[1];
  return '';
}

// Pad bits in GameUi.h, by the browser's button number.
const PAD = [[0, 1], [1, 2], [2, 4], [3, 8], [12, 16], [13, 32], [14, 64], [15, 128], [9, 256]];

const VERTEX = `#version 300 es
in vec2 at, uv; in vec4 color; uniform vec2 size; out vec2 vUv; out vec4 vColor;
void main() { vUv = uv; vColor = color; gl_Position = vec4(at.x / size.x * 2.0 - 1.0, 1.0 - at.y / size.y * 2.0, 0.0, 1.0); }`;
// The atlas is all coverage; a painting has colours too. The bias keeps small letters crisp.
const FRAGMENT = `#version 300 es
precision highp float; in vec2 vUv; in vec4 vColor; uniform sampler2D atlas; uniform float painted; out vec4 result;
void main() { vec4 t = texture(atlas, vUv, -0.5); float a = vColor.a * t.a; result = vec4(vColor.rgb * mix(vec3(1.0), t.rgb, painted) * a, a); }`;

// A pad that does not say it is Sony's counts as an Xbox one, whose own can also call themselves a "Wireless Controller".
export const isXbox = pad => !/DualSense|054c|Wireless Controller/i.test(pad.id) || /xbox|045e/i.test(pad.id);

export class Ui {
  static async load(canvas, sim) {
    const image = new Image(); image.src = atlasUrl; await image.decode();
    const hung = {};
    await Promise.all(Object.entries(paintings).map(async ([name, url]) => { const i = hung[name] = new Image(); i.src = url; await i.decode(); }));
    return new Ui(canvas, sim, image, hung);
  }

  constructor(canvas, sim, image, paintings) {
    this.canvas = canvas; this.sim = sim; this.image = image; this.paintings = paintings;
    this.held = 0; this.mouse = { x: -1, y: -1, click: false };
    for (const [name, i] of Object.entries(paintings)) { this.write(name); sim.uiPainting(i.width / i.height); }
    this.setUp();
    canvas.addEventListener('webglcontextlost', e => e.preventDefault());
    canvas.addEventListener('webglcontextrestored', () => this.setUp());
    addEventListener('pointermove', e => this.point(e));
    addEventListener('pointerdown', e => { if (e.target === canvas && e.button === 0) { this.point(e); this.mouse.click = true; } });
    document.addEventListener('pointerleave', () => { this.mouse.x = this.mouse.y = -1; });
    for (const [name, text] of levels) { this.write(name + text); const wrong = this.text(sim.levelFile(name.length)); if (wrong) console.error('Levels: ' + wrong); }
    for (const [name, text] of scenes) { this.write(name + text); const wrong = this.text(sim.sceneFile(name.length)); if (wrong) console.error('data/scenes: ' + wrong); }
    let saved = null; try { saved = localStorage.getItem(SAVED); } catch { /* storage is turned off */ }
    const from = name => +(new RegExp(name + '=(\\d+)').exec(location.hash)?.[1] ?? 0); // #course=3 or #lesson=2, from 1
    this.write(saved ?? ''); sim.uiStart(from('course'), from('lesson') - 1);
    this.readSettings();
    document.title = this.text(sim.uiName());
  }

  // A painting made on the way, in place of any other of that name.
  hang(name, picture) { if (this.hung[name]) this.gl.deleteTexture(this.hung[name]); delete this.hung[name]; this.paintings[name] = picture; this.write(name); this.sim.uiPainting(picture.width / picture.height); }

  // Text for the simulation, left where it will look for it, and text from it.
  write(text) { const b = new TextEncoder().encode(text), p = this.sim.uiWords(b.length); new Uint8Array(this.sim.memory.buffer, p, b.length).set(b); }
  text(address) { const m = new Uint8Array(this.sim.memory.buffer); return new TextDecoder().decode(m.subarray(address, m.indexOf(0, address))); }

  // The address comes first: working it out can replace the memory.
  doubles(address, count) { return new Float64Array(this.sim.memory.buffer, address, count); }

  readSettings() {
    const [swapSticks, volume, rumble] = this.doubles(this.sim.uiSettings(), 3); // the simulation itself reads the rest
    this.settings = { swapSticks: !!swapSticks, volume, rumble, keys: Array.from({ length: 14 }, (_, i) => this.text(this.sim.uiRideKey(i))) };
  }
  save() { try { localStorage.setItem(SAVED, this.text(this.sim.uiSave())); } catch { /* storage is turned off */ } }

  point(e) { const k = 720 / innerHeight; this.mouse.x = e.clientX * k; this.mouse.y = e.clientY * k; }
  found(name) { this.write(name); this.sim.uiFound(); }
  key(name) { this.write(name); this.sim.uiKey(); }
  hold(down, jump) { this.sim.uiHold(down ? 1 : 0); this.sim.uiHoldJump(jump ? 1 : 0); }

  // One frame. The simulation carries out what the menus ask, and says what is left for the page.
  step(pad, dt) {
    const { sim, mouse } = this;
    let held = 0;
    for (const [button, bit] of PAD) if (pad?.buttons[button]?.pressed) held |= bit;
    sim.uiPad(!pad ? 0 : isXbox(pad) ? 2 : 1, held & ~this.held, held, pad?.axes[0] ?? 0, pad?.axes[1] ?? 0, Math.max(pad?.buttons[6]?.value ?? 0, pad?.buttons[7]?.value ?? 0)); this.held = held;
    sim.uiMouse(mouse.x, mouse.y, mouse.click ? 1 : 0); mouse.click = false;
    const [paused, placed, marked, settingsChanged, quit] = this.doubles(sim.uiStep(dt), 5);
    if (settingsChanged) { this.readSettings(); this.save(); }
    return { paused: !!paused, placed: !!placed, marked: !!marked, settingsChanged: !!settingsChanged, quit: !!quit };
  }

  setUp() {
    const gl = this.gl = this.canvas.getContext('webgl2', { alpha: true, premultipliedAlpha: true, antialias: true, depth: false });
    const program = this.program = gl.createProgram();
    for (const [type, source] of [[gl.VERTEX_SHADER, VERTEX], [gl.FRAGMENT_SHADER, FRAGMENT]]) {
      const s = gl.createShader(type); gl.shaderSource(s, source); gl.compileShader(s); gl.attachShader(program, s);
    }
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error(gl.getProgramInfoLog(program));
    gl.useProgram(program); this.size = gl.getUniformLocation(program, 'size'); this.painted = gl.getUniformLocation(program, 'painted');
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    for (const [name, count, from] of [['at', 2, 0], ['uv', 2, 2], ['color', 4, 4]]) {
      const a = gl.getAttribLocation(program, name); gl.enableVertexAttribArray(a); gl.vertexAttribPointer(a, count, gl.FLOAT, false, FLOATS * 4, from * 4);
    }
    this.hung = {}; this.atlas = this.upload(this.image);
    gl.enable(gl.BLEND); gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  }

  upload(image) {
    const { gl } = this, texture = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, texture);
    gl.pixelStorei(gl.UNPACK_COLORSPACE_CONVERSION_WEBGL, gl.NONE);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, image); gl.generateMipmap(gl.TEXTURE_2D);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR_MIPMAP_LINEAR); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE); gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    return texture;
  }

  draw() {
    const { gl, sim, canvas } = this, w = Math.round(innerWidth * devicePixelRatio), h = Math.round(innerHeight * devicePixelRatio);
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; }
    const list = sim.uiDraw(w / h), count = sim.uiCount();
    gl.viewport(0, 0, w, h); gl.clearColor(0, 0, 0, 0); gl.clear(gl.COLOR_BUFFER_BIT);
    if (!count) return;
    gl.uniform2f(this.size, 720 * w / h, 720);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(sim.memory.buffer, list, count * FLOATS), gl.STREAM_DRAW);
    const run = (texture, painted, from, to) => { if (to > from) { gl.bindTexture(gl.TEXTURE_2D, texture); gl.uniform1f(this.painted, painted); gl.drawArrays(gl.TRIANGLES, from, to - from); } };
    let done = 0;
    for (let i = 0; i < sim.uiHung(); ++i) {
      const at = sim.uiHungAt(i), name = this.text(sim.uiHungName(i));
      run(this.atlas, 0, done, at); run(this.hung[name] ??= this.upload(this.paintings[name]), 1, at, done = at + 6);
    }
    run(this.atlas, 0, done, count);
  }
}
