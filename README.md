# EcoBattery

**A tiny Windows 11 program that makes background programs use less power while your laptop is on battery.**

The program you are using keeps full speed. Everything behind it runs in Windows efficiency mode. Plug the charger
in and everything goes back to normal.

- **Tiny:** one C file, a 24 KB program, about 1 MB of private memory (7 MB in RAM).
- **Idle by design:** no polling. It wakes up only when you switch window or the power source changes.
- **Polite:** no administrator rights, no service, no driver, no network access, no settings to learn.
- **Reversible:** it remembers what it slowed down and puts exactly that back.

## Install

1. Download the zip from the [latest release](https://github.com/KamalAraf/EcoBattery/releases/latest) and extract it.
2. Open a terminal in that folder and run:

```powershell
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

EcoBattery starts now and at every sign-in, for your user only. There is no window and no tray icon. The program is not
code signed, so Windows may show a warning; you can [build it yourself](#build-and-test) instead.

To remove it:

```powershell
powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall
```

## How it works

1. **Waiting.** EcoBattery sleeps until Windows reports a power change. Plugged in, that is all it does.
2. **Unplugged.** It asks Windows to be told when another window comes to the front, then looks at the running programs.
3. **Choosing.** These keep full speed:
   - the program in front, with all its processes (browsers use many);
   - anything started by the program in front, such as a compiler running in your terminal;
   - the desktop, input and sound parts of Windows.
4. **Slowing.** Every other program it is allowed to change is tagged as *EcoQoS*.
5. **Switching.** When you change window, the new program gets full speed back after 0.2 seconds and the old one slows down.
6. **Plugged in again.** Every tag it added is removed.

It leaves alone programs that run as administrator, system services, and programs that already manage their own
efficiency mode.

## Why it works

A CPU uses much more power at high speed than at low speed, and most background work is not urgent: syncing, checking
for updates, refreshing a hidden page. Doing it a little slower costs you nothing you can notice.

EcoQoS is the official Windows way to say "this is not urgent". For a program with that tag, Windows
[always selects the most efficient CPU frequency and schedules it on efficient cores](https://learn.microsoft.com/en-us/windows/win32/procthread/quality-of-service).
On processors with performance and efficiency cores, that leaves the fast cores to the program you are using.

### Doesn't Windows already do this?

Partly. This is what Microsoft documents for programs that set nothing themselves, compared with EcoBattery:

| Program | Windows alone, on battery | With EcoBattery, on battery |
| --- | --- | --- |
| In front | High | High |
| Visible, not in front | Medium | **Eco** |
| Playing sound in the background | High | **Eco** |
| Minimized or fully covered | Low (already efficient) | Eco |
| No window of its own | Decided by Windows case by case | **Eco** |

So expect the most from EcoBattery if you keep several windows visible or many helper programs running, and little if
everything else is minimized. **The battery gain has not been measured**: it depends on your laptop and on what you run.

## Good to know

- A heavy job left in the background, such as a render or a build, takes longer on battery. Bring its window to the
  front to give it full speed.
- If sound or a call stutters in the background on battery, please open an issue.
- If EcoBattery is ended from Task Manager while on battery, the programs it slowed stay that way until they restart.
  Use `EcoBattery.exe --stop` to close it cleanly.

## Build and test

You need GCC for Windows, for example `winget install BrechtSanders.WinLibs.POSIX.UCRT`.

```powershell
gcc -Os -s -Wall -mwindows -municode EcoBattery.c -o EcoBattery.exe
.\test.ps1
.\install.ps1
```

`test.ps1` checks the real effect, not a simulation of it: it starts a hidden process, reads its efficiency state from
Windows, opens a small window to test switching, and verifies that nothing stays slow afterwards. It uses `--force`,
which makes EcoBattery act as if the laptop were unplugged.

| Option | Effect |
| --- | --- |
| `--force` | Act as if on battery |
| `--stop` | Put everything back and close the running copy |

Tested on Windows 11 with an Intel Core i5-12450H.

## Credits

Inspired by [EnergyStar](https://github.com/imbushuo/EnergyStar). Written from scratch, with no shared code.

## License

[MIT](LICENSE)
