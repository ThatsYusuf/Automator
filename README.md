# Automator

**Lightweight Windows automation, built with a native C++ core.**

Automator records and replays keyboard and mouse input, executes configurable repetitive clicks, and lets users inspect and edit recorded sequences. Quick is designed for minimal memory and CPU overhead. Studio is an optional Python editor and the foundation for a more advanced workflow platform.

Current preview: **v2.1.1**. [Releases](https://github.com/ThatsYusuf/Automator/releases) · [Build instructions](#build-from-source) · [Report an issue](https://github.com/ThatsYusuf/Automator/issues)

## Performance

| Version | Windows x64 executable | Displayed idle memory | Displayed idle CPU |
|---|---:|---:|---:|
| 2.0 | 349 KiB (357,376 bytes) | 0.9 MB | 0% |
| 2.1 | 380 KiB (389,632 bytes) | 1.7 MB | 0% |
| **2.1.1** | **398 KiB (407,552 bytes)** | **1.7 MB** | **0%** |

These are initial observations on the author's Windows 11 MSI laptop (Intel Core Ultra 5 135H, 16 GB RAM), using Task Manager and Explorer file properties on 23 December 2026. They are not a controlled benchmark, and displayed 0% does not mean literally zero CPU consumption. No competitor performance claims are made. See [testing and benchmark plan](TESTING.md).

## Quick

- Record and replay keyboard and mouse actions with adjustable speed and repeat count.
- Configure autoclicking by count, interval and mouse button.
- Use a finite run or explicit continuous mode, with a global stop hotkey.
- Configure F-key shortcuts, playback countdown, pinning and idle system tray mode.
- Save local macros, open the macro library and retain settings.
- View live action counts and elapsed time during automation.

Quick is a native Windows x64 executable with no Python dependency. It uses Windows input hooks during recording and `SendInput` during playback. A cancellable high-resolution waitable timer is used on supported Windows versions with a fallback; idle work is event-driven and the recording engine is bounded.

| Default shortcut | Action |
|---|---|
| F8 | Record |
| F9 | Play |
| F7 | Start autoclicker |
| F10 | Stop |

## Studio

The optional Python/Tkinter editor opens, edits and saves the same portable macro format. Studio does not register input hooks or run macros automatically; users manually launch Quick for playback.

The longer-term goal is a visual automation studio with conditional workflows, scheduling, profiles and optional computer vision. Those are roadmap items, not implemented features.

## Architecture

```mermaid
flowchart LR
    Q[Quick - C++ / Win32] --> E[Native automation engine]
    E --> W[Windows input APIs]
    Q <--> M[Shared automacro file]
    S[Studio - Python / Tkinter] <--> M
    E --> T[Cancellable waitable timer]
```

| Component | Implementation |
|---|---|
| GUI | Native Win32 controls and GDI |
| Recording | Explicit local low-level input hooks |
| Playback | Native input events, cancellable worker thread |
| Persistence | Validated macro files, local INI settings |
| Studio | Python, Tkinter, paginated action editor |
| Build / tests | MSVC, Windows SDK, GCC, unittest, GitHub Actions |

## Build from source

On Windows 10/11 x64, install Visual Studio with the Desktop development with C++ workload. Open the **x64 Native Tools Command Prompt**, navigate to the repository and run:

```cmd
build-windows.cmd
bin\AutomatorQuick.exe
```

Close other instances of Automator first to avoid global shortcut conflicts.

For the optional Studio editor, install Python 3 with Tkinter and run:

```cmd
python studio/main.py
```

The GitHub Actions workflow runs the portable tests, compiles the Windows executable and uploads a build artifact when successful.

## Test

```sh
g++ -std=c++17 -Wall -Wextra -Werror tests/test_macro.cpp -o /tmp/test_macro
/tmp/test_macro
python -m unittest discover -s tests -p 'test_*.py'
```

Portable tests cover macro serialization, validation, playback speed scaling, repeat limits and click scheduling. Quick 2.1.1 was compiled and launched on Windows, and the prior 2.0/2.1 builds were smoke-tested. The full regression and timing suite remains a work in progress.

See [TESTING.md](TESTING.md) for the manual checks.

## Repository structure

```text
native/           C++ Quick, input engine, icon and macro format
studio/           Python macro editor and shared format
tests/            Portable C++ and Python tests
.github/workflows/ CI build and test pipeline
build-windows.cmd Windows build script
```

## Privacy and safe use

Macros and settings are stored locally. Recording requires confirmation; the app does not automatically transmit data or play opened files. Recorded keyboard actions can contain sensitive information: avoid entering passwords during recording, inspect macros before execution, and don't publish personal recordings. Use the application only for authorized automation, and test unfamiliar sequences in a disposable local window. Stop and held-input cleanup are best-effort; do not rely on automation in high-stakes applications.

The preview executable is not code-signed. The source and manual test plan are provided for inspection.

## Roadmap

- [x] Native recording and playback
- [x] Configurable autoclicker and global hotkeys
- [x] Compact native interface and original app icon
- [x] Shared macro format and basic Studio editor
- [ ] Advanced Studio timeline and named profiles
- [ ] Visual workflow conditions and scheduling
- [ ] Optional computer vision and OCR
- [ ] Reproducible cross-tool performance benchmarks
- [ ] Signed release distribution

## Author

Yusuf Hasan — Computer Engineering student, University of Birmingham. This project was developed with AI-assisted coding and iterative Windows testing. The original Python implementation is retained in repository history. See the repository's existing MIT license.
