# Pitfalls

Traps met on the dev PC – what goes wrong and how to avoid it. Commands and tools: [workflow.md](workflow.md); Steam Deck: [steam-deck.md](steam-deck.md).

- Windows paths in Python string literals (e.g. in a heredoc script editing docs): `\b`, `\f`, `\n`, `\t` become control characters (`docs\images\banner.png` lost its `\b`, `dat\flat.cmp` its `\f`) – use the Edit tool or a script file with raw strings, and check the result: `grep -c -P '[\x00-\x08\x0b\x0c]' <file>`. Doubling does not help in Claude's Bash tool: it turns `\\` in heredoc text into `\` before Python sees it (2026-11-01, also C++ test strings).

- The game treats a kill as a crash (run markers); **never answer "Yes"** to the reset dialog – it resets the configuration.
- After repeated crashes the game may reset `config.div` and delete `slashed-d3d6.cfg` → restore from backup. Back up any config file before changing it in a test.
- The game rewrites `config.div` on exit. The resolution lives in `config.div` **and** `slashed-d3d6.cfg` (offsets 0x0C/0x10).
- `config.lcl` needs `flat files` and `quickstart` – without them the game does not start.
- Before a run check that no `div.exe` is left (`Get-Process div`): a second instance exits at once. A `div.exe` hung on exit ignores `Stop-Process`/`taskkill /F` – ask the human to end it in Task Manager, then check `config.div`, `dgVoodoo.conf` and the run markers of that copy.
- An aborted `Start-GameTest.ps1` leaves `dgVoodoo.conf` windowed (with `-Windowed`) and `startup logo` in `config.div` – restore both.
- Windowed runs at 2560×1440: the window (2562×1474) is taller than the screen and the taskbar covers its bottom – no `click` in the bottom part; use the game's keys (`keylist.txt`).
- Full-screen runs: in the borderless full screen `PrintWindow` captures the game window normally; with `exclusive` it returns black (`-BLACK` shot) – a real all-black picture looks the same, so judge it from the run (movie, loading screen).
- In heredocs of the Bash tool, backslash escapes in inline Python and Windows paths in `sed` replacements get mangled – write scripts with the Write tool and change text with the Edit tool. A local guard reports control characters (all but tab, LF, CRLF) in changed text files after each tool call (Claude Code hook) and refuses commits with them (`pre-commit` hook in both repos).
- Display scaling: on a monitor above 100 % (the dev laptop: 150 %) the game draws into only part of its window and clicks miss unless the copy's `div.exe` has the Windows compatibility flag `HIGHDPIAWARE` (HKCU `Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers`, value name = full EXE path) – set it for every copy used in automated runs.
- A new git repo (e.g. `local\`) takes the global e-mail – set `git config user.email` to the noreply address in it before the first commit. `git merge -F -` reads no message from a heredoc here; use `-m`.
- **Merging stacked branches into `main`:** when each branch adds rows at the top of a `CHANGELOG.md` or `docs/test-results.md` table and `main` has rows there too, every merge conflicts; keeping both sides works, but a row a later branch *changed* then stays twice. After the last merge, `git diff <last branch> main` must show only what `main` itself brought.
- `build\release` and `build\Release` are the same folder (case-insensitive) – release output goes to `build\dist`.
- Fandom wikis: Cloudflare answers `curl` on pages and files with a bot check (never work around it); the MediaWiki API (`<wiki>/api.php?action=query…`) returns page text and CSS; files the human downloads in the browser (Chrome may save a font as `.sfnt`).
- Scheduled tasks made in Cowork: change the prompt in Cowork. `RemoteTrigger update` needs the whole `job_config` (~200 KB incl. Cowork's system prompt) inline, so retyping it risks breaking the task; check a change by `get` (the prompt sits in three places). `list_runs` does not show the runs of such a task – the human pastes the results.
