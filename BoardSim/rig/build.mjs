// Usage: node rig/build.mjs <board.wasm> <models.json> <out.html> [film.mp4]. See ../README.md for setup.
import { build } from 'esbuild';
import { readFileSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
const [wasm, models, out, film] = process.argv.slice(2), here = p => fileURLToPath(new URL(p, import.meta.url));
const made = { wasm: () => `export default "${readFileSync(wasm).toString('base64')}"`, models: () => `export default ${readFileSync(models, 'utf8')}`,
  film: () => `export default "${film ? `data:video/${film.split('.').pop()};base64,` + readFileSync(film).toString('base64') : ''}"`,
  mountain: () => `export default "${readFileSync(here('../data/mountain.bin')).toString('base64')}"` };
const r = await build({ entryPoints: [here('main.js')], bundle: true, minify: true, format: 'esm', target: 'es2022', write: false, loader: { '.png': 'dataurl', '.wav': 'dataurl', '.hlsl': 'text' }, nodePaths: (process.env.NODE_PATH ?? '').split(':').filter(Boolean),
  plugins: [{ name: 'made', setup(b) { b.onResolve({ filter: /^(wasm|models|mountain|film)$/ }, a => ({ path: a.path, namespace: 'made' })); b.onLoad({ filter: /.*/, namespace: 'made' }, a => ({ contents: made[a.path]() })); } }] });
const js = r.outputFiles[0].text.replaceAll('</script', '<\\/script');
writeFileSync(out, readFileSync(here('page.html'), 'utf8').replace('/*SCRIPT*/', () => js));
