# EcoBattery

A tiny Windows 11 program that saves battery. When the laptop is unplugged, programs in the background run in
Windows efficiency mode (EcoQoS): lower CPU speed and, on hybrid CPUs, the efficiency cores. The program you are
using, and anything it started, keeps full speed. Plugged in, EcoBattery does nothing and everything is put back.

One C file, no dependencies, no polling: it only wakes up when you switch window or the power source changes.

## Build and install

Needs GCC for Windows (for example `winget install BrechtSanders.WinLibs.POSIX.UCRT`).

```powershell
gcc -Os -s -Wall -mwindows -municode EcoBattery.c -o EcoBattery.exe
.\test.ps1                  # optional: checks the real effect on a hidden process
.\install.ps1               # current user, starts at sign-in
.\install.ps1 -Uninstall
```

## Good to know

- No administrator rights: programs running as administrator, and system services, are left alone.
- Programs that already manage their own efficiency mode are left alone.
- A heavy job left in the background (a render, a build) is slower on battery while its window is not in front.
- How much battery you gain depends on what runs in the background. It has not been measured.

Inspired by [EnergyStar](https://github.com/imbushuo/EnergyStar). Written from scratch, no shared code.
