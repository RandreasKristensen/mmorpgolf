"""Answers players' privacy requests against a server's database (docs/privacy.md).

Uses the database owner's existing `spacetime login`; its token is never printed.
"""
import argparse
import calendar
from datetime import date, datetime, timedelta, timezone
import hashlib
import json
from pathlib import Path
import re
import subprocess
import time
import urllib.error
import urllib.parse
import urllib.request

ROOT = Path(__file__).resolve().parents[2]
TABLES = json.loads((Path(__file__).parent / 'tables.json').read_text(encoding='utf-8'))['tables']
HOME = Path.home() / 'mmorpgolf-privacy'
KINDS = ('access', 'correction', 'deletion')
# Longer than the longest backup the host keeps (30 days).
DELETIONS_KEPT_DAYS = 35
REQUESTS_KEPT_DAYS = 365
VERIFY_TRIES = 5


class Refused(Exception):
    """The server answered, and said no."""


# --- The database ------------------------------------------------------------

def owner_token(token_file):
    text = token_file.read_text(encoding='utf-8') if token_file else subprocess.run(
        ['spacetime', 'login', 'show', '--token'], capture_output=True, text=True).stdout
    found = re.findall(r'(?<![A-Za-z0-9_-])eyJ[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+\.[A-Za-z0-9_-]+', text)
    if len(found) != 1:
        raise SystemExit('No owner token. Sign in with `spacetime login`, or pass --token-file.')
    return found[0]


def plain(value, kind):
    """A column's value as sent by the SQL endpoint, as plain JSON."""
    if 'Product' in kind:
        elements = kind['Product']['elements']
        values = list(value.values()) if isinstance(value, dict) else value
        names = [element['name'].get('some') for element in elements]
        plains = [plain(each, element['algebraic_type']) for each, element in zip(values, elements)]
        if names == ['__timestamp_micros_since_unix_epoch__']:
            return readable_micros(plains[0])
        if len(names) == 1 and str(names[0]).startswith('__'):
            return plains[0]
        return dict(zip(names, plains))
    if 'Sum' in kind:
        tag, inner = value if isinstance(value, list) else next(iter(value.items()))
        variant = kind['Sum']['variants'][int(tag)]
        name = variant['name'].get('some')
        content = plain(inner, variant['algebraic_type'])
        return content if name == 'some' else None if name == 'none' else {name: content}
    if 'Array' in kind and isinstance(value, list):
        return [plain(each, kind['Array']) for each in value]
    return value


def readable_micros(micros):
    if micros <= 0:
        return None
    return (datetime(1970, 1, 1, tzinfo=timezone.utc) + timedelta(microseconds=micros)).isoformat(timespec='seconds')


class Database:
    def __init__(self, server, name, token):
        parts = urllib.parse.urlsplit(server)
        if parts.scheme != 'https' and parts.hostname not in ('127.0.0.1', 'localhost', '::1'):
            raise SystemExit('The owner token is only sent over https, or to this machine.')
        self.server = server.rstrip('/')
        self.name = name
        self.base = f'{self.server}/v1/database/{urllib.parse.quote(name)}'
        self.token = token

    def post(self, path, body, content_type):
        request = urllib.request.Request(self.base + path, data=body.encode(), method='POST', headers={
            'Authorization': 'Bearer ' + self.token, 'Content-Type': content_type})
        try:
            with urllib.request.urlopen(request, timeout=30) as reply:
                return reply.read().decode()
        except urllib.error.HTTPError as error:
            raise Refused(f'{error.code}: {error.read().decode(errors="replace").strip()}') from None

    def rows(self, table, where=''):
        reply = json.loads(self.post('/sql', f'SELECT * FROM "{table}"' + (f' WHERE {where}' if where else ''), 'text/plain'))
        elements = reply[0]['schema']['elements']
        return [{element['name']['some']: plain(value, element['algebraic_type']) for element, value in zip(elements, row)}
                for row in reply[0]['rows']]

    def call(self, reducer, *arguments):
        self.post(f'/call/{reducer}', json.dumps(arguments), 'application/json')


def identity_hex(identity):
    text = identity if isinstance(identity, str) else f'{int(identity):064x}'
    return text.lower().removeprefix('0x')


class Account:
    """An account's keys, read before anything is deleted."""

    def __init__(self, database, account):
        self.id = account
        self.player = next(iter(database.rows('player', f'account_id = {account}')), None)
        self.logins = [identity_hex(row['identity']) for row in database.rows('account_login', f'account_id = {account}')]
        self.golfers = [row['golfer_id'] for row in database.rows('golfer_progress', f'account_id = {account}')]

    def rows(self, database, table):
        """The rows of `table` that are this account's own."""
        entry = TABLES[table]
        if 'account' in entry:
            wheres = [f'"{entry["account"]}" = {self.id}']
        elif 'golfer' in entry:
            wheres = [f'"{entry["golfer"]}" = {golfer}' for golfer in self.golfers]
        elif 'identity' in entry:
            wheres = [f'"{entry["identity"]}" = 0x{login}' for login in self.logins]
        else:
            wheres = []
        return [row for where in wheres for row in database.rows(table, where)]


def require_account(database, account):
    found = Account(database, account)
    if not found.player:
        raise SystemExit(f'No account {account}.')
    return found


# --- The register: request deadlines, and deletions a restored backup must repeat

def load_register():
    path = HOME / 'register.json'
    if path.exists():
        return json.loads(path.read_text(encoding='utf-8'))
    return {'next_request': 1, 'requests': [], 'deletions': []}


def save_register(register):
    today = date.today()
    register['deletions'] = [each for each in register['deletions']
                             if date.fromisoformat(each['on']) >= today - timedelta(days=DELETIONS_KEPT_DAYS)]
    register['requests'] = [each for each in register['requests'] if not each['closed']
                            or date.fromisoformat(each['closed']) >= today - timedelta(days=REQUESTS_KEPT_DAYS)]
    HOME.mkdir(parents=True, exist_ok=True)
    path = HOME / 'register.json'
    waiting = path.with_suffix('.tmp')
    waiting.write_text(json.dumps(register, indent=2), encoding='utf-8')
    waiting.replace(path)


def one_month_after(day):
    year, month = (day.year + 1, 1) if day.month == 12 else (day.year, day.month + 1)
    return date(year, month, min(day.day, calendar.monthrange(year, month)[1]))


def close_request(number):
    register = load_register()
    request = next((each for each in register['requests'] if each['id'] == number), None)
    if not request:
        raise SystemExit(f'No request {number}.')
    request['closed'] = date.today().isoformat()
    save_register(register)
    print(f'Request {number} closed.')


def received(args):
    register = load_register()
    day = date.fromisoformat(args.on) if args.on else date.today()
    request = {'id': register['next_request'], 'kind': args.kind, 'received': day.isoformat(),
               'due': one_month_after(day).isoformat(), 'closed': None}
    register['next_request'] += 1
    register['requests'].append(request)
    save_register(register)
    print(f'Request {request["id"]} ({args.kind}): answer by {request["due"]}.')


def requests(args):
    today = date.today()
    listed = [each for each in load_register()['requests'] if args.all or not each['closed']]
    for each in sorted(listed, key=lambda request: request['due']):
        days = (date.fromisoformat(each['due']) - today).days
        state = f'closed {each["closed"]}' if each['closed'] else f'{-days} days OVERDUE' if days < 0 else f'{days} days left'
        print(f'{each["id"]}: {each["kind"]}, received {each["received"]}, due {each["due"]}, {state}')
    if not listed:
        print('No open requests.')


# --- An account --------------------------------------------------------------

def find(args, database):
    if args.code:
        code = re.sub('[^A-Z0-9]', '', args.code.upper())
        now = datetime.now(timezone.utc).isoformat(timespec='seconds')
        accounts = [row['account_id'] for row in database.rows('support_code', f"code = '{code}'")
                    if (row['expires_at'] or '') > now]
        if not accounts:
            raise SystemExit('No account has that support code now. Ask the player for a new one.')
    elif args.name:
        wanted = args.name.strip().casefold()
        accounts = [row['account_id'] for row in database.rows('player') if row['display_name'].casefold() == wanted]
        if not accounts:
            raise SystemExit('No account has that name.')
        print('A name proves nothing: names are public. Ask for a support code before acting.')
    else:
        accounts = [args.account]
    for number in accounts:
        account = require_account(database, number)
        print(f'Account {number}: {account.player["display_name"] or "(no name)"}, '
              f'{"online" if account.player["online"] else "offline"}, sign-ins: {len(account.logins)}')


def readable_value(column, value):
    if isinstance(value, int) and re.search(r'(_at|_ms|_start)$', column):
        if value > 10**15:
            return readable_micros(value)
        if value > 10**12:
            return readable_micros(value * 1000)
    return value


def export_row(row, entry, own):
    kept = {column: readable_value(column, value) for column, value in row.items() if column not in entry.get('hide', [])}
    for column in entry.get('others', []):
        if column in kept and kept[column] not in (0, own):
            kept[column] = 'another player'
    return kept


def export(args, database):
    account = require_account(database, args.account)
    tables = {}
    for name, entry in TABLES.items():
        rows = account.rows(database, name)
        if rows:
            tables[name] = {'what': entry['why'], 'seen_by': entry['seen_by'],
                            'rows': [export_row(row, entry, account.id) for row in rows]}
    if 'tee_reservation' in tables:
        slots = [row for each in tables['tee_reservation']['rows']
                 for row in database.rows('tee_slot', f'slot_id = {each["slot_id"]}')]
        tables['tee_slot'] = {'what': 'The tee time booked.', 'seen_by': 'everyone',
                              'rows': [export_row(row, {}, account.id) for row in slots]}
    document = {
        'about': 'Everything the MMORPGOLF server keeps about this account. Times are UTC. '
                 'Your sign-in (such as your email) is kept by SpacetimeAuth, not in this file.',
        'made': datetime.now(timezone.utc).isoformat(timespec='seconds'),
        'account': account.id,
        'name': account.player['display_name'],
        'tables': tables,
    }
    path = args.out or HOME / 'exports' / f'mmorpgolf-account-{account.id}-{date.today().isoformat()}.json'
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(document, indent=2, ensure_ascii=False), encoding='utf-8')
    print(f'Wrote {path} ({len(tables)} tables). Send it to the player, then delete it.')


def rename(args, database):
    account = require_account(database, args.account)
    database.call('admin_rename_account', account.id, args.name)
    now = Account(database, account.id).player['display_name']
    print(f'Account {account.id} is now named {now}.')


def login_hash(login):
    return hashlib.sha256(login.encode()).hexdigest()


def left_over(database, account):
    """Tables that still hold or name the deleted account."""
    # A client reconnecting at once has a fresh account under the same login.
    fresh = {identity_hex(row['identity']) for login in account.logins
             for row in database.rows('account_login', f'identity = 0x{login}') if row['account_id'] != account.id}
    left = []
    for name, entry in TABLES.items():
        rows = account.rows(database, name)
        if 'identity' in entry:
            rows = [row for row in rows if identity_hex(row[entry['identity']]) not in fresh]
        for column in entry.get('others', []):
            rows += database.rows(name, f'"{column}" = {account.id}')
        if rows:
            left.append(name)
    return left


def delete_account(database, account):
    """Deletes an account the register remembers, and proves nothing is left."""
    register = load_register()
    entry = {'on': date.today().isoformat(), 'database': database.name, 'account': account.id,
             'logins': [login_hash(login) for login in account.logins]}
    # Written first, so a deletion cut short is never forgotten.
    register['deletions'].append(entry)
    save_register(register)
    try:
        database.call('admin_delete_account', account.id)
    except Refused as refusal:
        register['deletions'].remove(entry)
        save_register(register)
        raise SystemExit(f'Not deleted. {refusal}') from None
    for attempt in range(VERIFY_TRIES):
        left = left_over(database, account)
        if not left:
            print(f'Account {account.id} deleted; no row is left.')
            return
        time.sleep(1)
    raise SystemExit(f'Account {account.id} deleted, but rows are LEFT in: {", ".join(left)}')


def delete(args, database):
    account = require_account(database, args.account)
    name = account.player['display_name']
    if not args.yes:
        typed = input(f'Deleting account {account.id} cannot be undone. Type its name ({name or "no name: press enter"}): ')
        if typed != name:
            raise SystemExit('Not the name; nothing deleted.')
    delete_account(database, account)
    print('Still to do by hand: delete the player\'s user in the SpacetimeAuth dashboard (Users), found by the email\n'
          'they sign in with; answer them; delete any export; and later the mail (docs/privacy.md).')


def reapply(args, database):
    source = args.deleted_on or database.name
    deletions = [each for each in load_register()['deletions'] if each['database'] == source]
    back = []
    for each in deletions:
        account = Account(database, each['account'])
        # The number alone could be a newer account's after a restore.
        if account.player and any(login_hash(login) in each['logins'] for login in account.logins):
            back.append(account)
    print(f'{len(deletions)} remembered deletions on {source}; {len(back)} accounts are back on {database.name}.')
    if back and not args.yes and input('Delete them again? Type yes: ') != 'yes':
        raise SystemExit('Nothing deleted.')
    for account in back:
        delete_account(database, account)


def main():
    online = json.loads((ROOT / 'assets/play/online.json').read_text(encoding='utf-8'))
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--server', default=online['server_uri'])
    parser.add_argument('--database', default=online['database'])
    parser.add_argument('--token-file', type=Path)
    commands = parser.add_subparsers(dest='command', required=True)

    each = commands.add_parser('received', help='note a request, and when its answer is due')
    each.add_argument('kind', choices=KINDS)
    each.add_argument('--on', help='the day it came, as 2027-01-31 (default today)')
    each = commands.add_parser('requests', help='list open requests')
    each.add_argument('--all', action='store_true')
    each = commands.add_parser('close', help='close an answered request')
    each.add_argument('request', type=int)

    each = commands.add_parser('find', help='find an account')
    by = each.add_mutually_exclusive_group(required=True)
    by.add_argument('--code', help='the support code from SETTINGS, ACCOUNT')
    by.add_argument('--name')
    by.add_argument('--account', type=int)
    each = commands.add_parser('export', help='write everything kept about an account')
    each.add_argument('account', type=int)
    each.add_argument('--out', type=Path)
    each = commands.add_parser('rename', help="correct an account's name")
    each.add_argument('account', type=int)
    each.add_argument('name')
    each = commands.add_parser('delete', help='delete an account and check nothing is left')
    each.add_argument('account', type=int)
    each.add_argument('--yes', action='store_true', help='do not ask for the name')
    each = commands.add_parser('reapply', help='repeat remembered deletions after restoring a backup')
    each.add_argument('--deleted-on', help='the database they were made on, if the restored one has another name')
    each.add_argument('--yes', action='store_true')

    args = parser.parse_args()
    if args.command == 'received':
        return received(args)
    if args.command == 'requests':
        return requests(args)
    if args.command == 'close':
        return close_request(args.request)
    database = Database(args.server, args.database, owner_token(args.token_file))
    print(f'{database.name} on {database.server}')
    try:
        {'find': find, 'export': export, 'rename': rename, 'delete': delete, 'reapply': reapply}[args.command](args, database)
    except Refused as refusal:
        raise SystemExit(f'The server refused. {refusal}') from None


if __name__ == '__main__':
    main()
