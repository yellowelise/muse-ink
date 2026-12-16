import { createServer } from 'node:http'
import { DatabaseSync } from 'node:sqlite'
import { readFileSync } from 'node:fs'
import { randomBytes, createHash } from 'node:crypto'

const db = new DatabaseSync(process.env.INK_DB || 'ink.sqlite')
db.exec('PRAGMA journal_mode=WAL; PRAGMA busy_timeout=3000;')
db.exec(
  'CREATE TABLE IF NOT EXISTS paper(mac TEXT PRIMARY KEY, key TEXT UNIQUE, page TEXT, rev INTEGER DEFAULT 0, last INTEGER, metrics TEXT, code TEXT, expires INTEGER, used TEXT, failures INTEGER DEFAULT 0, mutation TEXT);' +
    'CREATE TABLE IF NOT EXISTS archive(mac TEXT, rev INTEGER, page TEXT, at INTEGER, PRIMARY KEY(mac, rev));' +
    'CREATE TABLE IF NOT EXISTS sessions(id TEXT PRIMARY KEY, mac TEXT, expires INTEGER)',
)
const query = (s) => db.prepare(s)
const hash = (s) => createHash('sha256').update(s).digest('hex')
const initial = {
  mode: 'home',
  title: 'Ciao, sono Ink.',
  text: 'Tocca Collega per aprire il tuo spazio.',
  mood: 'happy',
}
const routes = new Map([
  ['/', ['index.html', 'text/html']],
  ['/app.js', ['app.js', 'text/javascript']],
  ['/ink.css', ['ink.css', 'text/css']],
  ['/room.svg', ['room.svg', 'image/svg+xml']],
])
const attempts = new Map()
const fail = (status, message) => {
  throw Object.assign(new Error(message), { status })
}
const check = (v) => {
  if (!v) fail(400, 'Controlla i dati inseriti.')
}
function throttle(req, route, limit) {
  const key =
    route + ((req.headers['x-forwarded-for'] || '').split(',').pop().trim() || req.socket.remoteAddress)
  if (!attempts.has(key) && attempts.size > 10000) fail(429, 'Riprova tra un minuto.')
  const n = (attempts.get(key) || 0) + 1
  attempts.set(key, n)
  if (n > limit) fail(429, 'Riprova tra un minuto.')
}
setInterval(() => attempts.clear(), 60000).unref()
function clean(value, max) {
  check(typeof value === 'string' && [...value].length <= max && !/[\x00-\x08\x0b-\x1f]/.test(value))
  return value.trim()
}
function validate(p, now) {
  check(p && ['home', 'note', 'list', 'ask', 'focus'].includes(p.mode))
  const page = {
    mode: p.mode,
    title: clean(p.title, 36),
    text: clean(p.text ?? '', 240),
    mood: p.mood ?? 'calm',
  }
  check(page.title && ['busy', 'sleep', 'happy', 'calm'].includes(page.mood))
  if (['list', 'ask'].includes(page.mode)) {
    check(Array.isArray(p.items) && p.items.length > 0 && p.items.length <= 5)
    page.items = p.items.map((x) => clean(x, 36))
    check(page.items.every(Boolean))
    const field = p.mode === 'ask' ? 'answer' : 'done'
    page[field] = p[field] ?? 0
    check(
      Number.isInteger(page[field]) &&
        page[field] >= 0 &&
        page[field] <= (field === 'answer' ? p.items.length : (1 << p.items.length) - 1),
    )
  }
  if (page.mode === 'focus') {
    check(Number.isInteger(p.minutes) && p.minutes >= 1 && p.minutes <= 120)
    page.minutes = p.minutes
    page.until = now + p.minutes * 60
  }
  return page
}
function pageSave(row, page, now, mutation) {
  db.exec('BEGIN IMMEDIATE')
  try {
    const prev = query('SELECT rev FROM paper WHERE mac=?').get(row.mac)
    if (prev.rev !== row.rev) fail(409, 'Pagina aggiornata altrove. Ricarica.')
    row.rev++
    row.page = JSON.stringify(page)
    query('UPDATE paper SET rev=?,page=?,mutation=? WHERE mac=?').run(row.rev, row.page, mutation, row.mac)
    query('INSERT INTO archive VALUES(?,?,?,?)').run(row.mac, row.rev, row.page, now)
    query('DELETE FROM archive WHERE mac=? AND rev<=?').run(row.mac, row.rev - 40)
    db.exec('COMMIT')
  } catch (e) {
    db.exec('ROLLBACK')
    throw e
  }
}
function api(req, res, path, b) {
  const now = Math.floor(Date.now() / 1000)
  const mac = String(b.mac ?? '')
    .replace(/[:-]/g, '')
    .toUpperCase()
  if (path === '/api/sync') {
    const token = req.headers.authorization?.match(/^Bearer ([0-9a-f]{64})$/)?.[1]
    check(token && /^[0-9A-F]{12}$/.test(mac))
    let row = query('SELECT * FROM paper WHERE mac=?').get(mac)
    if (!row) {
      throttle(req, 'register', 8)
      query('INSERT INTO paper(mac,key,page) VALUES(?,?,?)').run(mac, hash(token), JSON.stringify(initial))
      row = query('SELECT * FROM paper WHERE mac=?').get(mac)
    }
    if (row.key !== hash(token)) fail(403, 'Dispositivo non autorizzato.')
    const metrics = {}
    for (const k of ['temp', 'humidity', 'battery', 'rssi', 'muse', 'shown']) {
      if (typeof b[k] === 'boolean' || Number.isFinite(b[k])) metrics[k] = b[k]
    }
    query('UPDATE paper SET last=?,metrics=? WHERE mac=?').run(now, JSON.stringify(metrics), mac)
    if (b.pair && /^[0-9a-f]{64}$/.test(b.pair) && row.used !== b.pair && row.code !== b.pair) {
      query('UPDATE paper SET code=?,expires=?,failures=0 WHERE mac=?').run(b.pair, now + 180, mac)
    } else if (!b.pair && row.code) {
      query('UPDATE paper SET used=code,code=NULL WHERE mac=?').run(mac)
    }
    let conflict = false
    if (b.page && b.mutation !== row.mutation) {
      check(typeof b.mutation === 'string' && /^[a-f0-9]{16}$/.test(b.mutation))
      if (row.rev === b.rev) pageSave(row, validate(b.page, now), now, b.mutation)
      else conflict = true
    }
    return {
      rev: row.rev,
      page: JSON.parse(row.page),
      paired: !!b.pair && row.used === b.pair,
      conflict,
      now,
    }
  }
  if (path === '/api/pair') {
    throttle(req, 'pair', 20)
    check(/^[0-9A-F]{12}$/.test(mac) && /^\d{8}$/.test(b.code))
    const row = query('SELECT * FROM paper WHERE mac=?').get(mac)
    if (!row?.code || row.expires <= now || row.failures >= 6 || row.code !== hash(mac + ':' + b.code)) {
      if (row?.code) query('UPDATE paper SET failures=failures+1 WHERE mac=?').run(mac)
      fail(403, 'Codice errato o scaduto. Tocca Collega sul Paper per riprovare.')
    }
    const token = randomBytes(32).toString('hex')
    query('UPDATE paper SET used=code,code=NULL WHERE mac=?').run(mac)
    query('DELETE FROM sessions WHERE expires<=? OR mac=?').run(now, mac)
    query('INSERT INTO sessions VALUES(?,?,?)').run(hash(token), mac, now + 2592000)
    res.setHeader(
      'Set-Cookie',
      '__Host-ink=' + token + '; HttpOnly; Secure; SameSite=Strict; Path=/; Max-Age=2592000',
    )
    return { ok: true }
  }
  const id = hash(req.headers.cookie?.match(/(?:^|; *)__Host-ink=([a-f0-9]{64})/)?.[1] || '')
  const row = query(
    'SELECT p.* FROM paper p JOIN sessions s ON p.mac=s.mac WHERE s.id=? AND s.expires>?',
  ).get(id, now)
  if (!row) fail(401, 'Collega il tuo M5Paper.')
  if (path === '/api/logout') {
    query('DELETE FROM sessions WHERE id=?').run(id)
    res.setHeader('Set-Cookie', '__Host-ink=; HttpOnly; Secure; SameSite=Strict; Path=/; Max-Age=0')
    return { ok: true }
  }
  if (path === '/api/show') {
    if (b.rev !== row.rev)
      fail(409, 'Il Paper è cambiato. Controlla la pagina corrente prima di inviare di nuovo.')
    pageSave(row, validate(b.page, now), now, null)
  } else if (path !== '/api/state') fail(404, 'Pagina assente.')
  const history = query('SELECT page,at,rev FROM archive WHERE mac=? ORDER BY rev DESC LIMIT 40').all(row.mac)
  return {
    mac: row.mac,
    page: JSON.parse(row.page),
    rev: row.rev,
    last: row.last,
    metrics: JSON.parse(row.metrics || '{}'),
    now,
    history: history.map((x) => ({ ...x, page: JSON.parse(x.page) })),
  }
}
export const server = createServer(async (req, res) => {
  res.setHeader('Cache-Control', 'no-store')
  res.setHeader('X-Content-Type-Options', 'nosniff')
  res.setHeader('Referrer-Policy', 'no-referrer')
  res.setHeader(
    'Content-Security-Policy',
    "default-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'self'; object-src 'none'",
  )
  res.setHeader('Content-Type', 'application/json; charset=utf-8')
  try {
    if (req.url === '/health') return res.end('{"ok":true}')
    if (req.method === 'GET' && routes.has(req.url)) {
      const [file, type] = routes.get(req.url)
      res.setHeader('Content-Type', type + '; charset=utf-8')
      return res.end(readFileSync(new URL('./public/' + file, import.meta.url)))
    }
    if (req.method !== 'POST' || !req.url.startsWith('/api/')) fail(404, 'Pagina assente.')
    check(req.headers['content-type']?.split(';')[0] === 'application/json')
    if (req.headers['sec-fetch-site'] === 'cross-site') fail(403, 'Origine non valida.')
    const parts = []
    let len = 0
    for await (const part of req) {
      len += part.length
      if (len > 8192) fail(413, 'Pagina troppo grande.')
      parts.push(part)
    }
    let body
    try {
      body = JSON.parse(Buffer.concat(parts))
    } catch {
      fail(400, 'JSON non valido.')
    }
    check(body && typeof body === 'object' && !Array.isArray(body))
    res.end(JSON.stringify(api(req, res, req.url, body)))
  } catch (e) {
    res.statusCode = e.status || 500
    if (!e.status) console.error(e.code || e.name)
    res.end(JSON.stringify({ error: e.status ? e.message : 'Errore interno.' }))
  }
})
if (process.env.NODE_ENV !== 'test') server.listen(Number(process.env.PORT || 3000), '0.0.0.0')
