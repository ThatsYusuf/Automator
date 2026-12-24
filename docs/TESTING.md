# Windows manual smoke test and performance plan

Run on a non-elevated Windows desktop using a disposable Notepad document or local test window. Never record credentials, submit real forms or automate a live transaction.

- Build via build-windows.cmd; launch the EXE without Python installed.
- Confirm F10 is registered; start a short recording using F8 and decline the prompt (no recording should occur).
- Record typing a harmless word and clicking a disposable window; stop with F10. Save, reopen and replay once at 100%; compare.
- Try 50% and 200% speed, repeats, multi-monitor positions, and a 10-second idle gap.
- Stop mid-playback and mid-autoclicking via F10; verify no input keeps repeating and no key/button remains held.
- Start autoclicker with 100 ms interval and 10 clicks over a harmless counter; expect ten clicks. Try a longer interval and cancel during the wait.
- Load malformed macros (negative delay, invalid type, reserved hotkey, invalid mouse button) and out-of-screen moves; verify safe rejection/stop.
- Open the same macro in Studio, edit a delay, save as a new macro, open in Quick; playback only after explicit Play.
- Close Quick mid-playback; verify activity stops.
- Test F10 already registered by another process; playback and recording must not start.

## Benchmark design (not yet measured)
Record Windows version, hardware, resolution, build configuration, and competitor versions. Use the same harmless test workload, duration, interval and foreground application. Capture executable size from file properties; CPU and working set from Task Manager/Performance Monitor; startup time from process launch to responsive window; timing error from a separate local test receiver logging input timestamps; stop latency from F10 to final injected event. Report median, p95 and sample count across repeated trials. Measure Quick and Studio separately; never compare installed size to a compressed download. Do not claim a performance advantage until data is collected.

## V2.1 regression tests
- Close earlier builds before launching. Verify initial UI dark controls, labels and editable inputs are all visible.
- Run a harmless finite 10-click job at 100 ms; confirm actual count and live stats.
- Set clicks to zero, accept the continuous confirmation, stop with F10; verify input stops. Repeat for a zero-loop macro. Decline confirmation and verify no input occurs.
- Change record/play/stop/clicker keys to distinct available F-keys. Test each. Try duplicate keys and a conflicting shortcut; validate error and safe rollback. Close and reopen to confirm preferences survive.
- Set countdown to 5 seconds, stop during countdown, confirm zero input. Repeat at 0 seconds in a harmless test window.
- Pin/unpin window. Send idle window to tray, restore via icon. Tray button must be disabled while active.
- Save a macro to the library, open the library folder, open the macro using Quick and Studio. Check compatibility with prior V2 files.
- Observe CPU and RAM both idle and during clicker/macro operation. Verify process terminates on window close. Record native executable size.
- Compare 10 ms, 100 ms, and 1000 ms requested intervals in an independent local input receiver. Report timing distribution and dropped/late clicks, not just requested frequency.

## 2.1.1 compact interface regression
- Close all older Quick versions; compile with the Visual Studio resource compiler and launch.
- Confirm the new icon appears on Explorer's executable, title bar, taskbar and notification area.
- Switch Macro, Clicker and Settings views. All controls must be readable and not overlap.
- Verify countdown and Stop remain visible across views, including while recording and playing.
- Switch views via Tab keyboard navigation; confirm hidden controls are not focusable.
- Start via each global shortcut while on a different view; verify correct view and execution.
- Repeat V2.1 functional smoke tests and remeasure idle CPU, memory, executable size.
