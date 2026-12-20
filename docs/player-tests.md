# Player tests

`src/Tests/run_tests.py --play FILE` plays a real file through the pinned LAV
Filters into the renderer, without a player, with disposable settings. Build
the tool with `src/Tests/build_file_playback_tests.cmd`.

| Option | What it does |
| --- | --- |
| `--scenarios` | Player sequences: fullscreen controls while paused, window size, zoom and pan, Ctrl+J, rotation, display change, frame step, seeking, stop and start. The picture is checked after every step. |
| `--replay REPORT` | Replays the player calls in a diagnostic report's log, in order and with the same gaps, using the report's settings (display mode and HDR switches off). `--session N` picks an older renderer session. |
| `--player-matrix` | `--scenarios` for every file in `src/Tests/player_matrix.json` (software decoding where it takes another path), four at a time, plus a summary. |
| `--soak N` | Opens, plays and closes the file (and every `--also FILE`) N times in one process, as PotPlayer does, and fails when GPU memory, private memory, handles, threads, GDI/USER objects or render time keep growing. |
| `--warp` | Renders on the Windows software adapter (WARP), a second driver besides the local GPU. |
| `--between DLL` | Puts a subtitle filter DLL (DirectVobSub, VSFilterMod, XySubFilter) into the graph unregistered, as in the report's graph, and checks that the first picture is not upside down against the same picture without it. |
| `--dll AX` | Uses another `FrankyRenderer.ax`, for example an older build or a release, to compare. |

After each step the check fails when a paused picture turns flat or black or
changes, when playback delivers no new frames, or when the renderer reports
an error.

## Renderer comparison

`src/Tests/compare_renderers.py` plays every file in
`src/Tests/player_matrix.json` (or the files given) with FrankyRenderer, MPC
Video Renderer and Windows' EVR through the same player steps, and reports
where FrankyRenderer alone differs: place, size and orientation of the
picture, the answers a player gets, and rough colours of SDR films. Where
the two references disagree, a person has to look.

- Needs `python src/Tools/fetch_test_filters.py` and
  `src/Tests/build_renderer_comparison_tests.cmd` once.
- `--dll AX` compares another build, `--keep FOLDER` keeps the pictures.
- Differences on purpose are listed with their reason in
  `src/Tests/renderer_differences.json`; `--all` shows them too.

## Routine

- **New bug report:** run `--replay` with the report and a file of the same
  kind before naming a cause. A cause outside the renderer, such as a GPU or
  driver, may only be suggested once the replay matches the log and still
  passes here. When a player call is listed as "Not replayed", add it to the
  test tool first.
- **Scenarios** are building blocks: when a report shows a sequence that no
  scenario covers yet, add it to `Scenarios()` in `test_file_playback.cpp`.
- **A fix:** the replay must fail with the build before the fix (`--dll`) and
  pass with the fix.
- `--player-matrix` runs four files at a time; use it when a change touches
  many picture kinds, not as a routine step.
