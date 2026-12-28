// Usage: node rig/build.mjs <board.wasm> <models.json> <out.html> [film.mp4]. See ../README.md for setup.
// MOUNTAIN=<full path> uses that file in place of data/mountain.bin.
// Brush marks in BoardSim/data/private, splats.png and bristles.png, are used in place of the plainer ones in Look.
// SOUNDS=<full path to a folder> uses the .wav files there in place of those of the same name in Sound.
// VOICES=<full path to a folder> holds the recordings made by Sound/make_voices.py, as .wav or .mp3. Without it nobody is heard.
// MUSIC=<full path to a folder> holds the tunes from Sound/Music/make_music.py, as .ogg or .mp3 to keep the page small. Without it there is no music.
import { build } from 'esbuild';
import { existsSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
const [wasm, models, out, film] = process.argv.slice(2), here = p => fileURLToPath(new URL(p, import.meta.url));
// Of the lines in scenes, those that this page can play.
const spoken = () => { const f = here('../data/private/spoken.txt'), kept = process.env.VOICES && existsSync(f) ? readFileSync(f, 'utf8').split('\n').filter(l => ['.wav', '.mp3'].some(e => existsSync(`${process.env.VOICES}/${l.split(' ')[0]}${e}`))) : []; return kept.length ? [['spoken', kept.join('\n')]] : []; };
const made = { wasm: () => `export default "${readFileSync(wasm).toString('base64')}"`, models: () => `export default ${readFileSync(models, 'utf8')}`,
  film: () => `export default "${film ? `data:video/${film.split('.').pop()};base64,` + readFileSync(film).toString('base64') : ''}"`,
  kept: () => { // the models that are not in this repository, in the order of Models::files
    const names = [...readFileSync(here('../core/Models.h'), 'utf8').matchAll(/"([\w.]+\.(?:shape|skin|person))"/g)].map(m => here(`../data/private/${m[1]}`));
    return `export default ${JSON.stringify(names.map(f => existsSync(f) ? readFileSync(f).toString('base64') : ''))}`; },
  voices: () => `export default ${JSON.stringify(Object.fromEntries((process.env.VOICES ? readdirSync(process.env.VOICES) : []).filter(f => /\.(wav|mp3)$/.test(f)).map(f => [f.slice(0, -4), readFileSync(`${process.env.VOICES}/${f}`).toString('base64')])))}`,
  tunes: () => `export default ${JSON.stringify(Object.fromEntries((process.env.MUSIC ? readdirSync(process.env.MUSIC) : []).filter(f => /\.(ogg|mp3)$/.test(f)).map(f => [f.slice(0, -4), readFileSync(`${process.env.MUSIC}/${f}`).toString('base64')])))}`,
  paintings: () => { // for the menus, by name; the ones that are not in this repository come last and win
    const files = ['../data/menu/', '../data/private/menu/'].filter(d => existsSync(here(d))).flatMap(d => readdirSync(here(d)).filter(f => f.endsWith('.png')).map(f => [f.slice(0, -4), 'data:image/png;base64,' + readFileSync(here(d + f)).toString('base64')]));
    return `export default ${JSON.stringify(Object.fromEntries(files))}`; },
  scenes: () => { const at = here('../data/scenes/'); return `export default ${JSON.stringify(readdirSync(at).filter(f => /\.(txt|scene)$/.test(f)).sort((a, b) => (b === 'cast.txt') - (a === 'cast.txt')).map(f => [f.replace(/\.\w+$/, ''), readFileSync(at + f, 'utf8')]).concat(spoken()))}`; }, // the cast first
  levels: () => { const at = here(process.env.LEVELS ?? '../../Levels') + '/'; return `export default ${JSON.stringify(readdirSync(at).filter(f => f.endsWith('.json')).sort().map(f => [f.slice(0, -5), readFileSync(at + f, 'utf8')]))}`; }, // the ones that players made
  stand: () => { // what the stone in core/Gem.h stands on: a shape and its pictures, none of them in this repository
    const f = n => here('../data/private/stand' + n), read = (n, kind) => existsSync(f(n)) ? kind + readFileSync(f(n)).toString('base64') : '';
    return `export default ${JSON.stringify({ shape: read('.shape', ''), ...Object.fromEntries(['color', 'normal', 'rough'].map(n => [n, read(`-${n}.jpg`, 'data:image/jpeg;base64,')])) })}`; },
  mountain: () => `export default "${readFileSync(process.env.MOUNTAIN ?? here('../data/mountain.bin')).toString('base64')}"` };
const r = await build({ entryPoints: [here('main.js')], bundle: true, minify: true, format: 'esm', target: 'es2022', write: false, loader: { '.png': 'dataurl', '.wav': 'dataurl', '.hlsl': 'text' }, nodePaths: (process.env.NODE_PATH ?? '').split(':').filter(Boolean),
  plugins: [{ name: 'painted', setup(b) { b.onResolve({ filter: /Look\/(splats|bristles)\.png$/ }, a => { const f = here('../data/private/' + a.path.split('/').pop()); return existsSync(f) ? { path: f } : null; }); } }, { name: 'picked', setup(b) { b.onResolve({ filter: /Sound\/\w+\.wav$/ }, a => { const f = `${process.env.SOUNDS ?? ''}/${a.path.split('/').pop()}`; return process.env.SOUNDS && existsSync(f) ? { path: f } : null; }); } }, { name: 'made', setup(b) { b.onResolve({ filter: /^(wasm|models|mountain|film|kept|voices|tunes|paintings|scenes|levels|stand)$/ }, a => ({ path: a.path, namespace: 'made' })); b.onLoad({ filter: /.*/, namespace: 'made' }, a => ({ contents: made[a.path]() })); } }] });
const js = r.outputFiles[0].text.replaceAll('</script', '<\\/script');
writeFileSync(out, readFileSync(here('page.html'), 'utf8').replace('/*SCRIPT*/', () => js));
