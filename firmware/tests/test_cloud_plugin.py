#!/usr/bin/env python3
"""Run anywhere: python3 firmware/tests/test_cloud_plugin.py
Runs the cloud add-on like Claude does, against a small mailbox on this computer."""
import http.server, json, os, pathlib, queue, subprocess, sys, tempfile, threading

SCRIPT = pathlib.Path(__file__).resolve().parents[2] / 'helper/cloud-plugin/scripts/state.py'
KEY = 'abcdefgh' * 4
got = queue.Queue()
failed = 0


class Box(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers['Content-Length'])))
        got.put((self.path, self.headers['Authorization'], body['state']))
        self.send_response(200)
        self.end_headers()

    def log_message(self, *_):
        pass


server = http.server.HTTPServer(('127.0.0.1', 0), Box)
threading.Thread(target=server.serve_forever, daemon=True).start()
ADDRESS = 'http://127.0.0.1:%d' % server.server_port


def check(name, ok):
    global failed
    if not ok:
        print('FAILED:', name)
        failed += 1


def hook(line, folder, event='prompt'):
    env = {**os.environ, 'TMPDIR': folder, 'NO_PROXY': '127.0.0.1', 'no_proxy': '127.0.0.1'}
    env.pop('CLAWDMENTINE_MAILBOX', None)
    if line is not None:
        env['CLAWDMENTINE_MAILBOX'] = line
    return subprocess.run([sys.executable, str(SCRIPT), event], input='{"session_id": "test"}', env=env,
                          capture_output=True, text=True, check=True).stdout


def arrives(wait):
    try:
        return got.get(timeout=wait)
    except queue.Empty:
        return None


# What copying adds to the line must not matter.
for name, line in {
    'the line as it is': f'{ADDRESS}#{KEY}',
    'a space in the address and one in the key': f'{ADDRESS[:12]} {ADDRESS[12:]}#{KEY[:9]} {KEY[9:]}',
    'a line break in the key': f'{ADDRESS}#{KEY[:9]}\r\n{KEY[9:]}',
    'hidden spaces': f'{ADDRESS}\u00a0#{KEY[:9]}\u200b{KEY[9:]}\ufeff',
    'quotes': f'"{ADDRESS}/#{KEY}"',
    'curly quotes': f'\u201c{ADDRESS}#{KEY}\u201d',
}.items():
    with tempfile.TemporaryDirectory() as folder:
        said = hook(line, folder)
        check(name + ' arrives', arrives(5) == ('/state', 'Bearer ' + KEY, 'thinking'))
        check(name + ' needs no message', said == '')

# A line that can't work is explained once in a chat, and the key is never repeated.
for name, line, words in (
    ('no key', 'https://box.example.dev', '#'),
    ('half a key', f'https://box.example.dev#{KEY[:20]}', '20 characters'),
    ("Clawdmentine's own line", f'box.example.dev#{KEY}', 'https://'),
    ('a broken address', f'https://box/x.dev#{KEY}', 'Copy'),
):
    with tempfile.TemporaryDirectory() as folder:
        said = hook(line, folder)
        answer = json.loads(said or '{}')
        extra = answer.get('hookSpecificOutput', {})
        check(name + ' is explained to the person', words in answer.get('systemMessage', ''))
        check(name + ' is explained to Claude', extra.get('hookEventName') == 'UserPromptSubmit'
              and answer['systemMessage'] in extra.get('additionalContext', ''))
        check(name + ' keeps the key secret', KEY[:8] not in said and 'box' not in said.replace('mailbox', ''))
        check(name + ' is said once', hook(line, folder) == '')

with tempfile.TemporaryDirectory() as folder:
    check('without the variable it stays quiet', hook(None, folder) == '')
with tempfile.TemporaryDirectory() as folder:
    check('only a new message from the person brings the explanation', hook('wrong', folder, 'tool') == '')
check('nothing else was sent', arrives(0.5) is None)

print('cloud add-on: %d failed' % failed if failed else 'cloud add-on: all fine')
sys.exit(failed > 0)
