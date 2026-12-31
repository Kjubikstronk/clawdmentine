import assert from 'node:assert'
import { spawn } from 'node:child_process'
import { mkdtempSync } from 'node:fs'
import { tmpdir } from 'node:os'
import { join } from 'node:path'
import { combine } from '../src/combine.js'

const MIN = 60_000, now = 1e9
const c = (state, ago, n = 1, since = ago) => ({ state, n, at: now - ago, since: now - since })
const is = (chats, state) => assert.equal(combine(chats, now).state, state)
is([], 'idle')
is([c('done', 1000), c('edit', 5000)], 'edit')          // one chat finished, another still works
is([c('needs-you', 1000), c('edit', 10)], 'needs-you')  // a new question comes first
is([c('needs-you', 3 * MIN), c('edit', 10)], 'edit')    // later the work shows again
is([c('needs-you', 3 * MIN)], 'needs-you')
is([c('needs-you', 1000, 1, 3 * MIN), c('run', 10)], 'run')
is([c('done', 1000)], 'done')
is([c('done', 2 * MIN)], 'idle')
is([c('run', 19 * MIN)], 'run')
is([c('run', 21 * MIN)], 'idle')

const port = 8799, base = `http://127.0.0.1:${port}`
const dev = spawn('npx', ['wrangler', 'dev', '--port', port, '--ip', '127.0.0.1', '--persist-to', mkdtempSync(join(tmpdir(), 'mailbox-'))],
  { stdio: ['ignore', 'pipe', 'pipe'], detached: true, env: { ...process.env, WRANGLER_SEND_METRICS: 'false', CI: '1' } })
let log = ''
dev.stdout.on('data', (d) => (log += d)); dev.stderr.on('data', (d) => (log += d))
try {
  for (let i = 0; ; i++) {
    try { await fetch(base); break } catch { if (i > 80) throw new Error('did not start: ' + log); await new Promise((r) => setTimeout(r, 500)) }
  }
  const post = (key, body) => fetch(base + '/state', { method: 'POST', headers: { Authorization: 'Bearer ' + key }, body: JSON.stringify(body) })
  const get = (key) => fetch(base + '/now', { headers: { Authorization: 'Bearer ' + key } })
  assert.equal((await get('')).status, 401)               // not set up yet
  assert.equal((await fetch(base + '/setup', { method: 'POST', headers: { Origin: 'https://evil.example' } })).status, 403)
  const html = await (await fetch(base + '/setup', { method: 'POST' })).text()
  const [write, read] = [...html.matchAll(/#([A-Za-z0-9_-]{32})"?</g)].map((m) => m[1])
  assert.ok(write && read && write !== read)
  for (const key of [write, read]) assert.match(key, /^[a-hjknp-vx-z]{32}$/)  // nothing easy to misread
  assert.ok((await (await fetch(base + '/setup', { method: 'POST' })).text()).includes('already set up'))
  assert.equal((await post(read, { chat: 'aaaaaaaa', state: 'edit' })).status, 401)
  assert.equal((await get(write)).status, 401)
  assert.equal((await post(write, { chat: 'aaaaaaaa', state: 'hello' })).status, 400)
  assert.equal((await post(write, { chat: 'aaaaaaaa', state: 'edit' })).status, 200)
  assert.equal((await post(write, { chat: 'bbbbbbbb', state: 'done' })).status, 200)
  assert.equal((await (await get(read)).json()).state, 'edit')
  await post(write, { chat: 'aaaaaaaa', state: 'done' })
  const one = await (await get(read)).json()
  await post(write, { chat: 'aaaaaaaa', state: 'done' })
  const two = await (await get(read)).json()
  assert.equal(two.state, 'done'); assert.notEqual(one.n, two.n)
  // A chat that repeats its state must not turn the counter back: two questions would look the same.
  const ask = async (chat) => { await post(write, { chat, state: 'needs-you' }); return (await (await get(read)).json()).n }
  await post(write, { chat: 'aaaaaaaa', state: 'edit' })
  const first = await ask('bbbbbbbb')
  await post(write, { chat: 'aaaaaaaa', state: 'edit' })
  assert.ok((await ask('cccccccc')) > first)
  console.log('mailbox: all fine')
  if (process.env.HOLD) { console.log('WRITE=' + write, 'READ=' + read); await new Promise((r) => setTimeout(r, +process.env.HOLD)) }
} finally { process.kill(-dev.pid) }
