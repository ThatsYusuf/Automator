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

These are initial observations on the author's Windows 11 MSI laptop (Intel Core Ultra 5 135H, 16 GB RAM), using Task Manager and Explorer file properties on 23 December 2026. They are not a controlled benchmark, and displayed 0% does not mean literally zero CPU consumption. No competitor performance claims are made. See [testing and benchmark plan](docs/TESTING.md).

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


## Build from source

On Windows 10/11 x64, install Visual Studio with the Desktop development with C++ workload. Open the **x64 Native Tools Command Prompt**, navigate to the repository and run:

```cmd
build-windows.cmd
bin\AutomatorQuick.exe
```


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

Yusuf Hasan — Computer Engineering student, University of Birmingham.  The original Python implementation is retained in repository history. See the repository's existing MIT license.
