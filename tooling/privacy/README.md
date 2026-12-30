# Privacy tools

For the server's owner; the procedure is [docs/privacy.md](../../docs/privacy.md).
Python's standard library only.

- `tables.json`: every server table, whose rows it holds, why and who sees them.
  Exports and deletions follow it. Keep it in step with the module;
  `tests/privacy_inventory_tests.cpp` checks it.
- `privacy.py`: answers requests on the database in `assets/play/online.json`, signed
  in as its owner (`spacetime login`). Its register and exports go to `~/mmorpgolf-privacy/`.
- `privacy_check.py`: tests all of it on a throwaway server it starts and removes itself.

```powershell
py -3 tooling/privacy/privacy.py received deletion
py -3 tooling/privacy/privacy.py requests
py -3 tooling/privacy/privacy.py find --code <support code>
py -3 tooling/privacy/privacy.py export <account>
py -3 tooling/privacy/privacy.py delete <account>
py -3 tooling/privacy/privacy.py close <request>
```

`rename <account> <name>` corrects a name; `reapply` repeats deletions after a
restored backup. `--server`, `--database` and `--token-file` go before the command.
The check needs the built module and course uploader, and the owner's
real database is never touched:

```powershell
py -3 tooling/privacy/privacy_check.py
```
