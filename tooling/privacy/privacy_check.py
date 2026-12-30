"""Proves privacy.py against the real server module, on a server of its own.

Starts a throwaway SpacetimeDB on a free loopback port with fresh data, plays
named accounts on it, and stops and deletes it. Never touches another database
or the CLI's login. Needs the module built (server/mmorpgolf_module/build/lib.wasm);
a tee booking is checked too once dev.ps1 has built the course uploader.
"""
import base64
import json
import os
from pathlib import Path
import secrets
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import urllib.parse
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
WASM = ROOT / 'server/mmorpgolf_module/build/lib.wasm'
UPLOADER = ROOT / 'build/local_server/uploader/x86_64-pc-windows-gnu/release/mmorpgolf-course-upload.exe'
PACKAGES = ROOT / 'assets/world/course_packages'
COURSE = 'big_hillside'
HUB = 'practice_ground'
DATABASE = 'privacy-check'

sys.path.insert(0, str(Path(__file__).parent))
import privacy  # noqa: E402

checks = 0


def check(what, passed, detail=''):
    global checks
    checks += 1
    print(('ok   ' if passed else 'FAIL ') + what)
    if not passed:
        raise SystemExit(f'failed: {what} {detail}')


def http(url, data=None, token=None, method='POST', content_type='application/octet-stream'):
    headers = {'Content-Type': content_type}
    if token:
        headers['Authorization'] = 'Bearer ' + token
    with urllib.request.urlopen(urllib.request.Request(url, data=data or b'', headers=headers, method=method), timeout=300) as reply:
        return reply.read()


def new_login(server):
    made = json.loads(http(server + '/v1/identity'))
    return made['identity'], made['token']


class Client:
    """One player's held-open connection, over the server's JSON protocol."""

    def __init__(self, server, login):
        self.identity, token = login
        parts = urllib.parse.urlsplit(server)
        self.socket = socket.create_connection((parts.hostname, parts.port), timeout=30)
        self.socket.sendall((
            f'GET /v1/database/{DATABASE}/subscribe HTTP/1.1\r\nHost: {parts.netloc}\r\nUpgrade: websocket\r\n'
            f'Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\nSec-WebSocket-Protocol: v1.json.spacetimedb\r\n'
            f'Sec-WebSocket-Key: {base64.b64encode(os.urandom(16)).decode()}\r\nAuthorization: Bearer {token}\r\n\r\n').encode())
        self.stream = self.socket.makefile('rb')
        status = self.stream.readline()
        if b' 101 ' not in status:
            raise RuntimeError(f'no connection: {status!r}')
        while self.stream.readline() not in (b'\r\n', b''):
            pass
        self.socket.settimeout(None)
        self.answers = {}
        self.arrived = threading.Condition()
        self.closed = False
        self.requests = 0
        threading.Thread(target=self.listen, daemon=True).start()
        self.query('SELECT * FROM my_support_code')  # returns once the module took the connection

    def send(self, opcode, payload):
        mask = os.urandom(4)
        size = len(payload)
        head = bytes([0x80 | opcode])
        head += bytes([0x80 | size]) if size < 126 else bytes([0xFE]) + struct.pack('>H', size)
        self.socket.sendall(head + mask + bytes(byte ^ mask[i % 4] for i, byte in enumerate(payload)))

    def listen(self):
        message = b''
        try:
            while True:
                first, second = self.stream.read(2)
                size = second & 0x7F
                if size == 126:
                    size = struct.unpack('>H', self.stream.read(2))[0]
                elif size == 127:
                    size = struct.unpack('>Q', self.stream.read(8))[0]
                payload = self.stream.read(size)
                opcode = first & 0x0F
                if opcode == 8:
                    break
                if opcode == 9:
                    self.send(10, payload)
                elif opcode in (0, 1):
                    message += payload
                    if first & 0x80:
                        self.take(json.loads(message))
                        message = b''
        except (OSError, ValueError):
            pass
        with self.arrived:
            self.closed = True
            self.arrived.notify_all()

    def take(self, message):
        key = answer = None
        if 'TransactionUpdate' in message:
            update = message['TransactionUpdate']
            if privacy.identity_hex(update['caller_identity']['__identity__']) != self.identity:
                return
            key = update['reducer_call']['request_id']
            answer = update['status'].get('Failed', '')
        elif 'SubscribeApplied' in message:
            applied = message['SubscribeApplied']
            key = f'view{applied["request_id"]}'
            answer = [json.loads(row) if isinstance(row, str) else row
                      for update in applied['rows']['table_rows']['updates'] for row in update['inserts']]
        elif 'SubscriptionError' in message:
            print(message['SubscriptionError'])
        elif 'OneOffQueryResponse' in message:
            reply = message['OneOffQueryResponse']
            key = 'query' + str(reply['message_id'])
            answer = reply
        with self.arrived:
            self.answers[key] = answer
            self.arrived.notify_all()

    def answer(self, key):
        with self.arrived:
            if not self.arrived.wait_for(lambda: key in self.answers or self.closed, timeout=60) or key not in self.answers:
                raise RuntimeError('the connection closed' if self.closed else f'no answer to {key}')
            return self.answers.pop(key)

    def call(self, reducer, *arguments):
        """The reducer's refusal, or '' when it went through."""
        self.requests += 1
        self.send(1, json.dumps({'CallReducer': {'reducer': reducer, 'args': json.dumps(arguments),
                                                 'request_id': self.requests, 'flags': 0}}).encode())
        return self.answer(self.requests)

    def view(self, name):
        """A view's rows as this player's game gets them: subscribed, as a plain query of a view answers empty."""
        self.requests += 1
        self.send(1, json.dumps({'SubscribeSingle': {'query': f'SELECT * FROM {name}', 'request_id': self.requests,
                                                     'query_id': {'id': self.requests}}}).encode())
        return self.answer(f'view{self.requests}')

    def query(self, sql):
        """(rows, error) of a query as this player."""
        self.requests += 1
        name = f'{self.requests:08x}'
        self.send(1, json.dumps({'OneOffQuery': {'message_id': name, 'query_string': sql}}).encode())
        reply = self.answer('query' + name)
        error = reply['error']
        if isinstance(error, dict):
            error = error.get('some')
        if error:
            return [], error
        return [json.loads(row) if isinstance(row, str) else row for table in reply['tables'] for row in table['rows']], ''

    def close(self):
        self.send(8, b'')
        self.socket.shutdown(socket.SHUT_RDWR)
        self.socket.close()


def tool(server, token_file, home, *arguments):
    """privacy.py as the owner runs it, with a register of its own."""
    command = [sys.executable, '-c',
               'import sys, pathlib; sys.path.insert(0, sys.argv.pop(1)); import privacy; '
               'privacy.HOME = pathlib.Path(sys.argv.pop(1)); privacy.main()',
               str(Path(__file__).parent), str(home), '--server', server, '--database', DATABASE,
               '--token-file', str(token_file), *arguments]
    done = subprocess.run(command, capture_output=True, text=True, stdin=subprocess.DEVNULL)
    return done.returncode, done.stdout + done.stderr


def wait_until(ready):
    until = time.monotonic() + 30
    while time.monotonic() < until:
        if ready():
            return True
        time.sleep(0.2)
    return False


def fixture_rows(owner, account, golfer, other):
    """Rows a long career leaves, which this short check does not play for."""
    now = int(time.time() * 1000000)
    owner_sql = lambda sql: owner.post('/sql', sql, 'text/plain')
    owner_sql(f"INSERT INTO golfer_statistic (id, golfer_id, statistic_id, value) VALUES (900001, {golfer}, 'shots', 12)")
    owner_sql(f"INSERT INTO xp_rollup (id, key, golfer_id, skill_id, month, amount) VALUES (900001, 'check', {golfer}, 'driving', 1, 5)")
    owner_sql(f"INSERT INTO world_flag (id, golfer_id, flag) VALUES (900001, {golfer}, 'check')")
    owner_sql('INSERT INTO tee_start (reservation_id, account_id, slot_id, course_id, world_id, scheduled_at, started_at, lateness) '
              f"VALUES (900001, {account}, 1, '{COURSE}', 1, {now}, {now}, 0)")
    owner_sql('INSERT INTO tee_start (reservation_id, account_id, slot_id, course_id, world_id, scheduled_at, started_at, lateness) '
              f"VALUES (900002, {other}, 1, '{COURSE}', 1, {now}, {now}, 0)")


def book(owner, client, account):
    """Books the first tee time the server takes, standing the golfer at the book."""
    x, _, z = json.loads((ROOT / 'assets/world/hub/hub.json').read_text(encoding='utf-8'))['hub']['book']['position']
    owner.post('/sql', f'UPDATE motion_state SET x = {x}, z = {z} WHERE account_id = {account}', 'text/plain')
    room = owner.rows('room_member', f'account_id = {account}')[0]['room_id']
    quarter = 15 * 60 * 1000000
    first = (int(time.time() * 1000000) // quarter + 1) * quarter
    refusal = ''
    for step in range(96):
        refusal = client.call('book_tee', room, 0, COURSE, first + step * quarter, False)
        if refusal != 'invalid_slot':
            break
    check('a tee time is booked', refusal == '', refusal)


def run(server, work):
    _, owner_token = new_login(server)
    token_file = work / 'owner.token'
    token_file.write_text(owner_token, encoding='utf-8')
    home = work / 'register'
    http(f'{server}/v1/database/{DATABASE}', WASM.read_bytes(), owner_token, method='PUT', content_type='application/wasm')
    owner = privacy.Database(server, DATABASE, owner_token)
    logins = [new_login(server) for _ in range(3)]
    payload = logins[0][1].split('.')[1]
    claims = json.loads(base64.urlsafe_b64decode(payload + '=' * (-len(payload) % 4)))
    audience = claims['aud'] if isinstance(claims['aud'], str) else claims['aud'][0]
    owner.call('admin_set_config', claims['iss'], audience, False, secrets.token_hex(32), False)

    amy = Client(server, logins[0])
    ben = Client(server, logins[1])
    check('two players name themselves', amy.call('claim_name', 'AMY') == '' and ben.call('claim_name', 'BEN') == '')
    ids = {row['display_name']: row['account_id'] for row in owner.rows('player')}
    account, other = ids['AMY'], ids['BEN']

    # Linking a second sign-in, then playing from the first again.
    check('a link code is made', amy.call('create_link_code') == '')
    code = owner.rows('link_code', f'account_id = {account}')[0]['code']
    second = Client(server, logins[2])
    check('a second sign-in is linked', second.call('redeem_link_code', code) == '')
    check('both sign-ins open the account', len(owner.rows('account_login', f'account_id = {account}')) == 2)
    check('the older connection is signed out', amy.call('create_support_code') != '')
    second.close()
    amy.close()
    check('the account stays when its player leaves',
          wait_until(lambda: not owner.rows('session', f'account_id = {account}')) and bool(owner.rows('player', f'account_id = {account}')))
    amy = Client(server, logins[0])

    check('both enter the hub', amy.call('join_course', HUB) == '' and ben.call('join_course', HUB) == '')
    check('both have support codes', amy.call('create_support_code') == '' and ben.call('create_support_code') == '')
    golfer = owner.rows('golfer_progress', f'account_id = {account}')[0]['golfer_id']
    fixture_rows(owner, account, golfer, other)
    booked = UPLOADER.exists()
    if booked:
        seeded = subprocess.run([str(UPLOADER), server, DATABASE, str(PACKAGES), str(token_file), '--course', COURSE],
                                capture_output=True, text=True)
        check('a course is there to book', seeded.returncode == 0, seeded.stdout + seeded.stderr)
        book(owner, amy, account)
    else:
        print('skip the tee booking: run tooling\\net\\dev.ps1 once to build the course uploader')

    # What another player can see.
    for name, entry in privacy.TABLES.items():
        if entry.get('event'):
            continue
        rows, error = ben.query(f'SELECT * FROM {name}')
        public = entry['seen_by'] == 'everyone' and 'view' not in entry
        if not public and not error:
            check(f'{name} is refused to a player', False)
        if public and error:
            check(f'{name} is public as listed', False, error)
    check('private tables are refused to players', True)
    leaks = []
    shown = {}
    for name, entry in privacy.TABLES.items():
        if entry['seen_by'] != 'player' or 'view' not in entry:
            continue
        view = entry['view']
        shown[view] = amy.view(view), ben.view(view)
        leaks += [view for row in shown[view][1] if row in shown[view][0]]
    check('no private view shows another account', not leaks, str(leaks))
    print('     views with rows for the player asking:', ', '.join(view for view, (own, _) in shown.items() if own))
    for view in ('my_support_code', 'my_golfer_progress', 'my_statistics', 'my_world_flags'):
        check(f'{view} shows its own player their rows', len(shown[view][0]) > 0)
    own_code = shown['my_support_code'][1]
    amy_code = owner.rows('support_code', f'account_id = {account}')[0]['code']
    check("a support code reaches only its player", len(own_code) == 1 and amy_code not in json.dumps(own_code))
    for reducer, arguments in (('admin_delete_account', [account]), ('admin_rename_account', [account, 'NOPE'])):
        check(f'{reducer} is refused to a player', ben.call(reducer, *arguments) != '')
    check('nothing was changed by the refused calls', owner.rows('player', f'account_id = {account}')[0]['display_name'] == 'AMY')
    player = owner.rows('player', f'account_id = {account}')[0]
    check('the public row holds no sign-in times', player['created_at'] is None and player['last_login'] is None, str(player))

    # The owner's tool.
    status, said = tool(server, token_file, home, 'find', '--code', f' {amy_code[:4].lower()}-{amy_code[4:]} ')
    check('find by support code', status == 0 and f'Account {account}: AMY, online, sign-ins: 2' in said, said)
    status, said = tool(server, token_file, home, 'find', '--code', 'ZZZZZZZZ')
    check('an unknown code finds nobody', status != 0, said)
    status, said = tool(server, token_file, home, 'rename', str(account), 'AMELIA')
    check('rename', status == 0 and owner.rows('player', f'account_id = {account}')[0]['display_name'] == 'AMELIA', said)
    status, said = tool(server, token_file, home, 'rename', str(account), 'BEN')
    check('a taken name is refused', status != 0 and 'name_taken' in said, said)
    file = work / 'export.json'
    status, said = tool(server, token_file, home, 'export', str(account), '--out', str(file))
    check('export', status == 0, said)
    text = file.read_text(encoding='utf-8')
    exported = json.loads(text)
    for name in ['player', 'account_login', 'session', 'support_code', 'golfer_progress', 'golfer_statistic', 'xp_rollup',
                 'world_flag', 'tee_start', 'room_member', 'player_bag'] + (['tee_reservation', 'tee_slot'] if booked else []):
        check(f'the export has {name}', name in exported['tables'])
    check('the export has no support code, token or secret', amy_code not in text and 'eyJ' not in text and 'server_secret' not in text)
    check('the export has nobody else', 'BEN' not in text and f'"account_id": {other}' not in text and logins[1][0] not in text)
    check('the export has readable times', exported['tables']['tee_start']['rows'][0]['started_at'].startswith('20'))

    # Deleting a player who is connected and booked.
    status, said = tool(server, token_file, home, 'delete', str(account))
    check('delete asks first', status != 0 and bool(owner.rows('player', f'account_id = {account}')), said)
    status, said = tool(server, token_file, home, 'delete', str(account), '--yes')
    check('delete leaves no row', status == 0 and 'no row is left' in said, said)
    if booked:
        slots = owner.rows('tee_slot')
        check('its place in the tee time is free', all(slot['booked_count'] == 0 for slot in slots), str(slots))
        check('no booking or its clock is left', not owner.rows('tee_reservation') and not owner.rows('tee_expiry'))
    check('its support code is gone with its clock', len(owner.rows('support_code')) == 1 and len(owner.rows('support_code_expiry')) == 1)
    check('the open connection is signed out', amy.call('create_support_code') == 'not_signed_in')
    check('the open connection cannot play on', amy.call('join_course', HUB) == 'not_signed_in')
    check('it wrote nothing back', not owner.rows('player', f'account_id = {account}') and not owner.rows('room_member', f'account_id = {account}'))
    check('the other player keeps everything', owner.rows('player', f'account_id = {other}')[0]['display_name'] == 'BEN'
          and len(owner.rows('tee_start')) == 1 and ben.call('create_support_code') == '')
    register = (home / 'register.json').read_text(encoding='utf-8')
    check('the register holds no name or sign-in', 'AMELIA' not in register and logins[0][0] not in register)
    amy.close()

    for number in (0, 2):
        again = Client(server, logins[number])
        row = owner.rows('account_login', f'identity = 0x{logins[number][0]}')[0]
        fresh = owner.rows('player', f'account_id = {row["account_id"]}')[0]
        check('a deleted sign-in starts afresh', row['account_id'] != account and fresh['display_name'] == '')
        progress = owner.rows('golfer_progress', f'account_id = {row["account_id"]}')
        check('with no old progress', len(progress) == 1 and progress[0]['golfer_id'] != golfer and progress[0]['holes_completed'] == 0)
        again.close()

    # A restored backup: the deleted account is back under its number.
    status, said = tool(server, token_file, home, 'reapply', '--yes')
    check('reapply finds nothing while the deletion stands', status == 0 and ' 0 accounts are back' in said, said)
    # The owner's own calls connect too, with an unnamed account for as long as each lasts.
    check('unnamed accounts go with their connections', wait_until(lambda: not any(
        owner.rows('account_login', f'identity = 0x{logins[number][0]}') for number in (0, 2))))
    # Ben stands in for the restored account: the register is told he was deleted,
    # first under another sign-in's hash, as a newer account of that number would be.
    path = home / 'register.json'
    register = json.loads(path.read_text(encoding='utf-8'))
    register['deletions'].append({**register['deletions'][0], 'account': other})
    path.write_text(json.dumps(register), encoding='utf-8')
    status, said = tool(server, token_file, home, 'reapply', '--yes')
    check('reapply leaves a newer account of the same number', ' 0 accounts are back' in said
          and bool(owner.rows('player', f'account_id = {other}')), said)
    register['deletions'][-1]['logins'] = [privacy.login_hash(logins[1][0])]
    path.write_text(json.dumps(register), encoding='utf-8')
    status, said = tool(server, token_file, home, 'reapply', '--yes')
    check('reapply deletes a restored account', status == 0 and ' 1 accounts are back' in said
          and not owner.rows('player', f'account_id = {other}')
          and not owner.rows('account_login', f'account_id = {other}'), said)

    status, said = tool(server, token_file, home, 'received', 'deletion', '--on', '2027-01-31')
    check('a request is due in a month', '2027-02-28' in said, said)
    status, said = tool(server, token_file, home, 'close', '1')
    check('a request is closed', status == 0 and 'No open requests' in tool(server, token_file, home, 'requests')[1], said)
    ben.close()


def main():
    if not WASM.exists():
        raise SystemExit(f'Build the server module first: {WASM} is missing.')
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    server = f'http://127.0.0.1:{port}'
    work = Path(tempfile.mkdtemp(prefix='mmorpgolf-privacy-check-'))
    log = open(work / 'server.log', 'wb')
    started = subprocess.Popen(['spacetime', 'start', '--listen-addr', f'127.0.0.1:{port}', '--data-dir', str(work / 'data'),
                                '--non-interactive'], stdout=log, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL)
    try:
        def up():
            try:
                return bool(http(server + '/v1/ping', method='GET') is not None)
            except OSError:
                return False
        if not wait_until(up):
            raise SystemExit('the check\'s own server did not start:\n' + (work / 'server.log').read_text(errors='replace'))
        run(server, work)
        print(f'all {checks} checks passed')
    finally:
        # The CLI runs the server as its child.
        if os.name == 'nt':
            subprocess.run(['taskkill', '/PID', str(started.pid), '/T', '/F'], capture_output=True)
        else:
            started.terminate()
        started.wait(timeout=30)
        log.close()
        for _ in range(20):
            shutil.rmtree(work, ignore_errors=True)
            if not work.exists():
                break
            time.sleep(0.5)


if __name__ == '__main__':
    main()
