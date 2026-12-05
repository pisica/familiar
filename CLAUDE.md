# Working on Familiar

## Tests

Tests protect behavior that users or their data rely on: the notes file
format, never losing typing or hand-written lines, never stopping a process
Familiar didn't start, paste conversion, the command-line names. They must not
pin labels, menu contents, error wording, styling or layout.

- **Never modify or delete an existing test without asking first.** This
  includes loosening a check (e.g. an exact comparison becoming "contains").
- **If a change makes a test fail, stop and explain:** which test, why it
  failed, and whether it looks like an intended behavior change or a bug. Let
  the user decide before touching the code or the test.
- New tests for new behavior are fine to add, but list them in the summary.
- For a bug fix, first write a test that fails because of the bug, then fix it.
- When reporting work, list test changes separately from code changes.

Edits under `tests/` ask for approval (see `.claude/settings.json`), including
shell commands that look like they change test files.
