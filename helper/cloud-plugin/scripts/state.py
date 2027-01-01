#!/usr/bin/env python3
"""Tells a Clawdmentine what this cloud session is doing.

Runs as a Claude Code hook. Sends a state word, a random number for this chat and
nothing else: no prompts, no file names, no project names. The mailbox address and
key come from the cloud environment's variable CLAWDMENTINE_MAILBOX, so neither is
in this plugin. Without the variable it only keeps a small log in the temp folder.
"""
import fcntl, json, os, re, secrets, subprocess, sys, tempfile, time

ACTIVITY = {'Read': 'read', 'Edit': 'edit', 'Write': 'edit', 'NotebookEdit': 'edit', 'Bash': 'run', 'PowerShell': 'run',
            'Grep': 'search', 'Glob': 'search', 'WebSearch': 'search', 'WebFetch': 'search'}
RESEND = 120        # repeat an unchanged state this often, so the mailbox knows he is still busy
MIN_GAP = 4         # seconds between two sends while only the kind of step changes


def asks_person(tool, args):
    """True for steps that leave a question with the person."""
    if tool in ('AskUserQuestion', 'ExitPlanMode') or tool.endswith('__request_decision'):
        return True
    return tool.endswith('__post_message') and args.get('update_type') == 'needs_you'


def step(state, event, data):
    """Changes `state` for one hook event. `asked` and `quiet` last until the turn ends."""
    tool, args = data.get('tool_name') or '', data.get('tool_input') or {}
    if event == 'prompt':
        state.update(now='thinking', asked=False, quiet=False)
    elif event == 'tool':
        state['now'] = ACTIVITY.get(tool, 'tool')
        if tool in ('AskUserQuestion', 'ExitPlanMode'):
            state['now'] = 'needs-you'      # Claude waits here until it is answered
        elif asks_person(tool, args):
            state['asked'] = True           # Claude goes on, the question stays open
        if tool.endswith('__no_reply_needed'):
            state['quiet'] = True
    elif event in ('tooldone', 'compacted'):
        state['now'] = 'thinking'
    elif event == 'ask':
        state['now'] = 'needs-you'
    elif event == 'compact':
        state['now'] = 'tidying'
    elif event == 'stop':
        state['now'] = 'needs-you' if state.get('asked') else 'idle' if state.get('quiet') else 'done'
    elif event == 'error':
        state['now'] = 'error'
    elif event in ('idle', 'end'):
        state['now'] = 'idle'


def mailbox():
    """Address and key from the variable. No space or quote belongs in them, so those came from copying."""
    line = re.sub('[\\s\u200b-\u200d\u2060\ufeff"\'`\u201c-\u201e\u2018-\u201a]', '', os.environ.get('CLAWDMENTINE_MAILBOX', ''))
    address, _, key = line.partition('#')
    return address.rstrip('/'), key


def problem(address, key):
    """Why this line can't work, in words for the person and without any part of it. Empty if it's fine."""
    if not address and not key:
        return ''
    if not key:
        return 'the # or the key after it is missing'
    if not re.match(r'https://|http://127\.0\.0\.1:', address):
        return "it doesn't start with https://. The line without it is the one for Clawdmentine's own web page"
    if len(key) != 32:
        return 'the part after the # has %d characters, but it should have 32' % len(key)
    if not re.fullmatch(r'https://[A-Za-z0-9.-]+|http://127\.0\.0\.1:\d+', address) or not re.fullmatch('[A-Za-z0-9_-]+', key):
        return 'there is a character in it that does not belong there'
    return ''


def explain(why):
    """Shows the person a note, and tells Claude too, because some apps don't show such notes."""
    note = ("Clawdmentine can't see this cloud session, because the CLAWDMENTINE_MAILBOX line is not right: " + why + '. '
            'Copy the first line from your note again, all of it, into the environment variables and start a new session.')
    print(json.dumps({'systemMessage': note, 'hookSpecificOutput': {'hookEventName': 'UserPromptSubmit',
          'additionalContext': note + ' The person may not have seen this note yet. The line holds a key, so it should stay out of the chat.'}}))


def send(folder):
    """Sends the newest state. One sender at a time, so an old state never lands last."""
    address, key = mailbox()
    with open(os.path.join(folder, 'send.lock'), 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        with open(os.path.join(folder, 'state.json')) as f:
            state = json.load(f)
        sent = os.path.join(folder, 'sent')
        last = open(sent).read() if os.path.exists(sent) else ''
        if last == str(state['n']):
            return
        body = json.dumps({'chat': state['chat'], 'state': state['now']})
        # The key goes in through stdin, so it never shows in a process list.
        config = 'url = "%s/state"\nheader = "Authorization: Bearer %s"\n' % (address, key)
        ok = subprocess.run(['curl', '-sf', '-m', '8', '-o', os.devnull, '-H', 'Content-Type: application/json',
                             '-d', body, '-K', '-'], input=config.encode()).returncode == 0
        if ok:
            with open(sent, 'w') as f:
                f.write(str(state['n']))


def main():
    event = sys.argv[1]
    folder = sys.argv[2] if event == 'send' else None
    if folder:
        return send(folder)
    try:
        data = json.load(sys.stdin)
    except ValueError:
        data = {}
    session = re.sub(r'[^A-Za-z0-9-]', '', str(data.get('session_id') or 'x'))[:64]
    folder = os.path.join(tempfile.gettempdir(), 'clawdmentine-cloud', session)
    os.makedirs(folder, mode=0o700, exist_ok=True)
    path = os.path.join(folder, 'state.json')
    with open(os.path.join(folder, 'state.lock'), 'w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            with open(path) as f:
                state = json.load(f)
        except (OSError, ValueError):
            state = {'chat': secrets.token_hex(4), 'n': 0, 'told': '', 'at': 0}
        step(state, event, data)
        why = problem(*mailbox())
        if why and event == 'prompt' and not state.get('explained'):
            state['explained'] = True
            explain(why)
        now, busy = time.time(), ('thinking', 'tool', 'read', 'edit', 'run', 'search')
        gap = now - state['at']
        changed = state['now'] != state['told']
        small = state['now'] in busy and state['told'] in busy
        due = gap >= RESEND or (changed and (not small or gap >= MIN_GAP))
        if due:
            state.update(told=state['now'], at=now, n=state['n'] + 1)
        with open(path + '.new', 'w') as f:
            json.dump(state, f)
        os.replace(path + '.new', path)
        with open(os.path.join(folder, 'log'), 'a') as f:
            f.write('%s %s %s%s\n' % (time.strftime('%H:%M:%S'), event, state['now'], ' sent' if due and not why else ''))
    if due and not why and mailbox()[0]:
        # In the background, so Claude never waits for the mailbox.
        subprocess.Popen([sys.executable, os.path.abspath(__file__), 'send', folder], stdin=subprocess.DEVNULL,
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)


if __name__ == '__main__':
    try:
        main()
    except Exception:
        pass  # a buddy must never get in Claude's way
