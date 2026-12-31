// Turns the states of all cloud chats into the one state Clawdmentine shows.
export const STATES = ['thinking', 'tool', 'read', 'edit', 'run', 'search', 'tidying', 'needs-you', 'done', 'error', 'idle']
const MIN = 60_000
// How long a state counts when nothing newer arrives, in case the last message got lost.
const LASTS = { 'needs-you': 60 * MIN, done: MIN, error: MIN, idle: 0 }
const lasts = (s) => LASTS[s] ?? 20 * MIN
const isBusy = (s) => !(s in LASTS)
// A new question is shown first. After this long, other chats that work show again.
const ASK_FIRST = 2 * MIN

export const alive = (c, now) => now - c.at < lasts(c.state)

export function combine(chats, now) {
  const live = chats.filter((c) => alive(c, now)).sort((a, b) => b.at - a.at)
  const find = (test) => live.find(test)
  const pick =
    find((c) => c.state === 'needs-you' && now - c.since < ASK_FIRST) ||
    find((c) => isBusy(c.state)) ||
    find((c) => c.state === 'needs-you') ||
    find((c) => c.state === 'error') ||
    find((c) => c.state === 'done')
  // "n" changes with every new "done", so he celebrates each one.
  return pick ? { state: pick.state, n: pick.n } : { state: 'idle', n: 0 }
}
