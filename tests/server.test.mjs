import test from 'node:test'
import assert from 'node:assert/strict'
import { createHash, randomBytes } from 'node:crypto'
process.env.INK_DB = ':memory:'
process.env.NODE_ENV = 'test'
const { server } = await import('../server.mjs')
test('device pairing, archive isolation, conflict detection and revocation', async (t) => {
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve))
  t.after(() => server.close())
  async function send(path, body, auth = {}, status = 200) {
    const res = await fetch('http://127.0.0.1:' + server.address().port + '/api/' + path, {
      method: 'POST',
      headers: { 'content-type': 'application/json', ...auth },
      body: JSON.stringify(body),
    })
    const data = await res.json()
    assert.equal(res.status, status, JSON.stringify(data))
    return { ...data, cookie: res.headers.get('set-cookie')?.split(';')[0] }
  }
  async function device(mac) {
    const auth = { authorization: 'Bearer ' + randomBytes(32).toString('hex') }
    const code = String(10000000 + Math.floor(Math.random() * 89999999))
    const pair = createHash('sha256')
      .update(mac + ':' + code)
      .digest('hex')
    await send('sync', { mac, pair }, auth)
    const { cookie } = await send('pair', { mac, code })
    await send('pair', { mac, code }, {}, 403)
    assert.equal((await send('sync', { mac, pair }, auth)).paired, true)
    return { mac, auth, web: { cookie } }
  }
  const a = await device('020000000001'),
    b = await device('020000000002')
  await send('sync', { mac: a.mac }, b.auth, 403)
  await send('state', { mac: a.mac }, {}, 401)
  const page = { mode: 'list', title: 'Prova', items: ['Caffè', 'Appunti'] }
  await send('show', { page, rev: 0 }, a.web)
  await send('show', { page, rev: 0 }, a.web, 409)
  await send('show', { page: { ...page, items: [] }, rev: 1 }, a.web, 400)
  const update = { mac: a.mac, page: { ...page, done: 1 }, rev: 1, mutation: randomBytes(8).toString('hex') }
  for (let i = 0; i < 2; i++) assert.equal((await send('sync', update, a.auth)).rev, 2)
  assert.equal(
    (await send('sync', { ...update, mutation: randomBytes(8).toString('hex') }, a.auth)).conflict,
    true,
  )
  const state = await send('state', {}, a.web)
  assert.equal(state.page.done, 1)
  assert.equal(state.history.length, 2)
  assert.deepEqual((await send('state', { mac: a.mac }, b.web)).history, [])
  const prompt = { mode: 'ask', title: 'Che cosa leggo?', items: ['Romanzo', 'Saggio'] }
  await send('show', { page: prompt, rev: 0 }, b.web)
  await send('sync', {
    mac: b.mac, rev: 1, page: { ...prompt, answer: 2 }, mutation: randomBytes(8).toString('hex'),
  }, b.auth)
  assert.equal((await send('state', {}, b.web)).page.answer, 2)
  const timer = await send('show', { rev: 2, page: { mode: 'focus', title: 'Studio', minutes: 25 } }, b.web)
  assert.equal(timer.page.until - timer.now, 1500)
  for (let rev = 3; rev < 43; rev++) {
    await send('show', { page: { mode: 'note', title: 'Prova ' + rev }, rev }, b.web)
  }
  const history = (await send('state', {}, b.web)).history
  assert.equal(history.length, 40)
  assert.equal(history[39].rev, 4)
  const code = '00002371'
  const pair = createHash('sha256').update(b.mac + ':' + code).digest('hex')
  await send('sync', { mac: b.mac, pair }, b.auth)
  const replacement = await send('pair', { mac: '02:00:00:00:00:02', code })
  await send('state', {}, b.web, 401)
  assert.equal((await send('state', {}, { cookie: replacement.cookie })).rev, 43)
  assert.equal((await send('state', {}, a.web)).rev, 2)
  await send('logout', {}, a.web)
  await send('state', {}, a.web, 401)
})
