# RoboCopy Oberon

A small Robocopy front end in Component Pascal (the Oberon family), built with BlackBox 1.7.2.
It is a separate program from the Delphi RoboCopyUI and keeps its own jobs in
`%LOCALAPPDATA%\RoboCopyOberon\Jobs`.

- **Run:** `dist\RoboCopyOberon.exe`. It is a single file and needs nothing else, so it can be copied anywhere.
- **Open in the IDE:** `BlackBox IDE.lnk`
- **Build and test:** `pwsh -NoProfile -File build.ps1`. The tests copy files in `%TEMP%\RoboCopyOberonTest`.
- **Make the exe:** `pwsh -NoProfile -File build-exe.ps1` (builds, tests, then links and packs; needs `C:\Tools\BlackBox`)

## Files

| Source | Purpose |
|---|---|
| `src/Main.cp` | windows, buttons, live log |
| `src/Forms.cp` | generates the two forms in `Robo/Rsrc` |
| `src/Jobs.cp` | job storage, command line, start/stop, exit codes |
| `src/Win.cp`, `src/Shell.cp` | Windows API helpers |
| `src/App.cp` | program start |
| `src/Test.cp` | automated tests |
| `src/Link.cp`, `src/exe.lst` | makes the single exe |
| `src/Make.cp`, `src/make.lst` | build helper and build order |

`src/*.cp` is the master copy; each build overwrites `Robo/Mod/*.odc`. After editing in the IDE, run
`RoboMake.Pull` to write the changes back to `src`. To change the forms in the form designer, first remove
`!RoboForms.Make` from `src/make.lst`, or the next build replaces them.

## Notes

- Jobs run on their own: closing the window does not stop them, and the next start reconnects.
- The mouse wheel scrolls the log after you click in it (BlackBox sends the wheel to the focused control).
- Not included: log history, size estimate and progress bar, tray icon, drag and drop.

## License

MIT, see `LICENSE`. The exe also contains parts of BlackBox, which has its own license; see `THIRD-PARTY-NOTICES.txt`.
