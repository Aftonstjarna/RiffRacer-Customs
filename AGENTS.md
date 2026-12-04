# Riff Racer Customs agent guide

- Keep the game installation, stock archives and `mods/` read-only; write
  exports into mod folders or working copies, and run importer tests against
  temporary output folders.
- Keep changes minimal and strictly within task scope; prefer reusing existing
  editor/native utilities over new abstractions.
- Name UI buttons and menus concisely as verb + object (`Import PNG livery`,
  `Export mod`), not sentences; tooltips state scope and values briefly.
- Wiki-first: keep user guides in the ReRiff wiki rather than adding new
  repository Markdown files.
- Require explicit user approval of the full changelog before publishing a
  stable release (`rr-customs/main`); beta prereleases (`X.X.X-beta.N`) do not
  require changelog approval.
- Do not commit, push, tag, publish packages or post GitHub comments unless
  asked; preserve uncommitted changes and unrelated files.
- Run `python3 scripts/check_repo_rules.py` plus the affected `LiveryMaker`
  build/tests; report only checks that actually ran.
