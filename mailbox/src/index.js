// Clawdmentine's mailbox: a tiny Cloudflare Worker that only you use.
//
//   POST /state   a cloud chat leaves its state here      (write key, HTTPS only)
//   GET  /now     Clawdmentine asks what Claude is doing  (read key, plain HTTP allowed)
//   GET  /        the setup page, which hands out both keys once
//
// It keeps a state word, a random chat number and the time, and forgets old ones.
// The board has too little memory for HTTPS, so its key can only read that one word.
import { DurableObject } from 'cloudflare:workers'
import { STATES, alive, combine } from './combine.js'

const json = (o, status = 200) => Response.json(o, { status, headers: { 'Cache-Control': 'no-store' } })
// Small letters only, without those that are easy to misread (i l o, m w). 32 of them are about 140 bits.
const LETTERS = 'abcdefghjknpqrstuvxyz'
const newKey = () => {
  let key = ''
  while (key.length < 32) {
    const [b] = crypto.getRandomValues(new Uint8Array(1))
    if (b < 252) key += LETTERS[b % 21]  // 252 = 12 * 21, so every letter is equally likely
  }
  return key
}
const bearer = (r) => (r.headers.get('Authorization') || '').replace(/^Bearer /, '')

async function same(a, b) {
  const enc = new TextEncoder()
  const [x, y] = await Promise.all([a, b].map((s) => crypto.subtle.digest('SHA-256', enc.encode(s))))
  return crypto.subtle.timingSafeEqual(x, y)
}

export class Mailbox extends DurableObject {
  async claim() {
    if (await this.ctx.storage.get('keys')) return null
    const keys = { write: newKey(), read: newKey() }
    await this.ctx.storage.put('keys', keys)
    return keys
  }
  async allowed(kind, key) {
    const keys = await this.ctx.storage.get('keys')
    return !!keys && !!key && (await same(keys[kind], key))
  }
  async put(key, chat, state) {
    if (!(await this.allowed('write', key))) return false
    const now = Date.now()
    const chats = (await this.ctx.storage.get('chats')) || {}
    const old = chats[chat]
    const again = old && old.state === state && state !== 'done'
    const n = again ? old.n : ((await this.ctx.storage.get('n')) || 0) + 1
    chats[chat] = { state, n, at: now, since: again ? old.since : now }
    for (const [id, c] of Object.entries(chats)) if (!alive(c, now)) delete chats[id]
    // The counter only goes up. An unchanged state keeps its chat's own number.
    await this.ctx.storage.put(again ? { chats } : { chats, n })
    return true
  }
  async now(key) {
    if (!(await this.allowed('read', key))) return null
    return combine(Object.values((await this.ctx.storage.get('chats')) || {}), Date.now())
  }
}

const page = (body) =>
  new Response(
    `<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>Clawdmentine's mailbox</title><style>
body{font:17px/1.5 system-ui,sans-serif;background:#fff6ea;color:#4a2c1a;max-width:34rem;margin:3rem auto;padding:0 1.2rem}
button{font:inherit;font-weight:600;background:#f58a3c;color:#3a1d08;border:0;border-radius:1rem;padding:.7rem 1.4rem;cursor:pointer}
code{display:block;background:#fff;border-radius:.8rem;padding:.8rem;margin:.4rem 0 1.4rem;overflow-wrap:anywhere;user-select:all}
.box code{margin-bottom:.5rem}.box{margin-bottom:1.6rem}.box button{padding:.4rem 1rem}
</style><h1>Clawdmentine's mailbox</h1>${body}</html>`,
    { headers: { 'Content-Type': 'text/html; charset=utf-8', 'Cache-Control': 'no-store', 'Referrer-Policy': 'same-origin', 'X-Frame-Options': 'DENY' } },
  )

// A line with a Copy button. If the browser refuses to copy, the line gets selected instead.
const box = (line) => `<div class="box"><code>${line}</code><button type="button" onclick="copy(this)">Copy</button></div>`
const COPY = `<script>
async function copy(b) {
  const line = b.previousElementSibling
  try { await navigator.clipboard.writeText(line.textContent); b.textContent = 'Copied' }
  catch { getSelection().selectAllChildren(line); b.textContent = 'Selected, now press Ctrl+C or Cmd+C' }
}
</script>`

export default {
  async fetch(request, env) {
    const url = new URL(request.url)
    const store = env.MAILBOX.get(env.MAILBOX.idFromName('mine'))
    const route = `${request.method} ${url.pathname}`

    if (route === 'GET /now') {
      const now = await store.now(bearer(request))
      return now ? json(now) : json({ error: 'wrong key' }, 401)
    }
    // Everything else stays private on the way.
    const local = url.hostname === 'localhost' || url.hostname === '127.0.0.1'
    if (url.protocol !== 'https:' && !local) return json({ error: 'use https' }, 403)

    if (route === 'POST /state') {
      let m
      try { m = JSON.parse((await request.text()).slice(0, 200)) } catch { return json({ error: 'not JSON' }, 400) }
      if (!m || !/^[0-9a-f]{8}$/.test(m.chat) || !STATES.includes(m.state)) return json({ error: 'unknown state' }, 400)
      return (await store.put(bearer(request), m.chat, m.state)) ? json({ ok: true }) : json({ error: 'wrong key' }, 401)
    }
    if (route === 'GET /') {
      return page('<p>This gives you two lines to copy. They are shown <b>only once</b>, so keep this page open until both are in place.</p><form method="post" action="/setup"><button>Show my two lines</button></form>')
    }
    if (route === 'POST /setup') {
      const origin = request.headers.get('Origin')
      if (origin && origin !== url.origin) return json({ error: 'wrong page' }, 403)
      const keys = await store.claim()
      if (!keys) return page('<p>This mailbox is already set up, and its lines are shown only once. If you lost them, or if you never opened this page before, delete this Worker in Cloudflare and install it again.</p>')
      return page(`<p><b>Copy the first and the last line into a note now.</b> Use the Copy buttons, not a screenshot: text read from a picture often gets letters wrong. Keep the note private.</p>
<h2>1. For Claude's cloud</h2><p>Add this line to your cloud environment's variables:</p>${box(`CLAWDMENTINE_MAILBOX="${url.origin}#${keys.write}"`)}
<p>In the same place, allow this address under network access:</p>${box(url.hostname)}
<h2>2. For Clawdmentine</h2><p>Paste this on his own web page, under Cloud work:</p>${box(`${url.host}#${keys.read}`)}${COPY}`)
    }
    return json({ error: 'not found' }, 404)
  },
}
