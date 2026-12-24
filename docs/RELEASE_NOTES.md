# Automator v2.1.1 — native Quick preview

The original Python macro recorder has evolved into a small native C++ Windows application. This release keeps the basic Studio editor separate so Quick does not need a Python runtime.

## Highlights

- Compact dark interface with Macro, Clicker and Settings tabs.
- Original app icon, configurable global hotkeys and a visible Stop control.
- Mouse and keyboard recording, adjustable playback speed, finite/continuous repeat, and native autoclicker.
- Persistent settings, local macro library, system tray mode and live execution statistics.
- Cancellable native waitable timer with a fallback and bounded macro storage.
- Optional Python Studio editor and automated source-build workflow.

## Initial performance

On the author's Windows 11 laptop, Quick 2.1.1 compiled and launched at 407,552 bytes (398 KiB), with 1.7 MB visible idle memory and 0% displayed idle CPU. These are single-machine observations, not a formal benchmark.

## Requirements and limitations

Windows x64. The Quick executable is unsigned. The Studio editor is a separate Python app and remains an early preview. The automated and manual test plan is included; advanced Studio workflows and computer vision are not yet available.

## Getting started

Launch AutomatorQuick.exe after verifying the file and its source. Default shortcuts: F8 record, F9 play, F7 autoclicker, F10 stop. Keep recordings local and do not record sensitive information. See README.md for build instructions and TESTING.md for verification steps.
