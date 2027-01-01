// What answers at download.joshrutz.com: hands out the installer from storage (R2) and counts downloads.
// It keeps totals for a day, country and source, and nothing about single visitors: no addresses, cookies or ids.
//
//   /heelside?from=<site>   sends you to the newest installer; <site> is where the visitor came from
//   /latest.json            what the newest version is, read by the game and the page
//   /Heelside-Setup-N.exe   the file; the game adds ?from=update
//   /numbers?key=...        the totals, for us

const today = () => new Date().toISOString().slice(0, 10);

const source = url => {
  const from = (url.searchParams.get('from') || '').toLowerCase().replace(/^www\./, '');
  return /^[a-z0-9.-]{1,60}$/.test(from) ? from : 'direct';
};

// A download must never fail because it couldn't be counted.
async function count(env, what, url, request) {
  try {
    const add = env.DB.prepare(`INSERT INTO downloads (day, what, country, source, version, total) VALUES (?1, ?2, ?3, ?4, ?5, 1)
      ON CONFLICT (day, what, country, source, version) DO UPDATE SET total = total + 1`)
      .bind(today(), what, request.cf?.country || '??', source(url), url.pathname.match(/\d+/)?.[0] || '0');
    await add.run().catch(async () => {
      await env.DB.exec('CREATE TABLE IF NOT EXISTS downloads (day TEXT, what TEXT, country TEXT, source TEXT, version TEXT, total INTEGER, PRIMARY KEY (day, what, country, source, version))');
      await add.run();
    });
  } catch (error) { console.log('not counted', error.message); }
}

async function file(request, env, ctx, url) {
  const name = url.pathname.slice(1);
  if (request.method === 'HEAD') {
    const head = await env.FILES.head(name);
    return new Response(null, head ? { headers: headers(head, name, head.size) } : { status: 404 });
  }
  let found;
  try {
    found = await env.FILES.get(name, { range: request.headers, onlyIf: request.headers });
  } catch { return new Response('No such part of the file', { status: 416 }); }
  if (!found) return new Response('Not here', { status: 404 });
  if (!found.body) return new Response(null, { status: 412 });
  const asked = request.headers.has('range') && found.range;
  const start = asked ? found.range.offset ?? found.size - found.range.suffix : 0;
  const length = asked ? found.range.length ?? found.size - start : found.size;
  const out = headers(found, name, length);
  if (asked) out.set('content-range', `bytes ${start}-${start + length - 1}/${found.size}`);
  // A browser that carries on after a break asks for the rest, so only the first part is a start and the last an end.
  if (start === 0) ctx.waitUntil(count(env, 'started', url, request));
  const through = new FixedLengthStream(length);
  ctx.waitUntil(found.body.pipeTo(through.writable).then(
    () => start + length === found.size ? count(env, 'finished', url, request) : undefined, () => {}));
  return new Response(through.readable, { status: asked ? 206 : 200, headers: out });
}

function headers(object, name, length) {
  return new Headers({
    'content-type': 'application/octet-stream', 'content-length': String(length), 'accept-ranges': 'bytes', etag: object.httpEtag,
    'content-disposition': `attachment; filename="${name}"`, 'cache-control': 'private, max-age=0', 'x-robots-tag': 'noindex',
  });
}

async function numbers(env, url) {
  if (!env.NUMBERS_KEY || url.searchParams.get('key') !== env.NUMBERS_KEY) return new Response('Not here', { status: 404 });
  const sum = `SUM(CASE WHEN what = 'started' THEN total ELSE 0 END) AS started, SUM(CASE WHEN what = 'finished' THEN total ELSE 0 END) AS finished`;
  const table = async (title, by, where, order, limit = 60) => {
    const { results } = await env.DB.prepare(`SELECT ${by} AS name, ${sum} FROM downloads WHERE ${where} GROUP BY name ORDER BY ${order} LIMIT ${limit}`).all();
    return `<h2>${title}</h2><table><tr><th></th><th>Started</th><th>Finished</th></tr>` + results.map(r => `<tr><td>${r.name}</td><td>${r.started}</td><td>${r.finished}</td></tr>`).join('') + '</table>';
  };
  const fresh = "source <> 'update'";
  let body;
  try {
    body = (await Promise.all([
      table('New downloads and updates', "CASE WHEN source = 'update' THEN 'Updates from the game' ELSE 'New downloads' END", '1', 'name'),
      table('New downloads by country', 'country', fresh, 'started DESC'),
      table('Where they came from', 'source', fresh, 'started DESC'),
      table('By day', 'day', fresh, 'name DESC'),
      table('By version', 'version', '1', 'CAST(name AS INTEGER) DESC'),
    ])).join('');
  } catch { body = '<p>No downloads yet.</p>'; }
  return new Response(`<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Heelside downloads</title>
<style>body{font:16px system-ui;max-width:40em;margin:2em auto;padding:0 1em}table{border-collapse:collapse;width:100%}td,th{padding:.3em .6em;border-bottom:1px solid #ccc;text-align:right}td:first-child{text-align:left}</style>
<h1>Heelside downloads</h1>${body}`, { headers: { 'content-type': 'text/html;charset=utf-8', 'cache-control': 'no-store', 'referrer-policy': 'no-referrer', 'x-robots-tag': 'noindex' } });
}

export default {
  async fetch(request, env, ctx) {
    const url = new URL(request.url);
    if (request.method !== 'GET' && request.method !== 'HEAD') return new Response('Only for reading', { status: 405 });
    if (url.pathname === '/numbers') return numbers(env, url);
    if (/^\/Heelside-Setup-\d+\.exe$/.test(url.pathname)) return file(request, env, ctx, url);
    if (url.pathname !== '/latest.json' && url.pathname !== '/heelside') return new Response('Not here', { status: 404 });
    const latest = await env.FILES.get('latest.json');
    if (!latest) return new Response('Nothing to download yet', { status: 404 });
    if (url.pathname === '/heelside')
      return new Response(null, { status: 302, headers: { location: `/${(await latest.json()).file}?from=${source(url)}`, 'cache-control': 'no-store' } });
    return new Response(latest.body, { headers: { 'content-type': 'application/json', 'cache-control': 'no-cache', 'access-control-allow-origin': '*' } });
  },
};
