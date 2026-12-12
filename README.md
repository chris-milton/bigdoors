# Big Doors

![Big Doors, hauled part open on a new car](docs/screenshot.png)

A physics simulation of big telescoping stage doors that part at the center, worked entirely by hand. There is no motor: a stagehand hauls a rope, and the panels run, strike, coast and settle on their own momentum.

Each half of the doors is a row of panels on parallel tracks, the lead panel at the center furthest upstage. Haul the doors open and the lead panel slides in behind its neighbor until it strikes that panel's bumper and pushes it along, then the pair strike the next, and so on out to the jamb panel, until the whole stack stands in the wings behind the proscenium. Haul them shut and the lead panel runs out from behind the stack, snatching up each panel on its pickup catch in turn. Let go of the rope at any point and the doors coast, slowing on the track's friction, bouncing a little off whatever they hit.

## What's simulated

- **The panels.** Each has its own mass (built of a timber frame and a hard skin, by its area), rolls on carriers with rolling friction, and stands still unless pushed harder than friction holds it.
- **The stops.** Between neighboring panels: a felt-faced bumper when a panel has run all the way behind the next, and a pickup catch when two panels overlap by only a hand's width. The lead panels stop at the center, and the jamb panels at the jamb (shut) or the end of the track (open). Each strike bounces back part of its closing speed and flashes on the stage and the plan.
- **The rope.** An endless loop over a pulley at each end of the track, the two lead panels clamped to opposite runs, so one haul parts both halves. It stretches a little, has its own weight, and drags on its pulleys.
- **The stagehand.** Hauls up to their strength, less the faster the rope already runs (their hands can only go so fast), and takes a moment to get a grip.
- **The set.** The doors hang in a show portal: a broad green glitter border edged in gold, with a run of chaser lamps around the opening that chase all the time the window is up. The doors carry a sunburst with confetti stars and a gold star on a medallion, painted across all the panels, so the picture breaks apart as they telescope. The set keeps its own colors whatever the desktop theme.
- **Behind the doors.** Pick what the doors reveal from the menu (or step through with `P`): a mystery prize under a cloth, the host, a new car, a dinette set, a living room suite, a trip to the tropics, or nothing at all. The prizes come with a model presenting them. The host and the models are the app's own generic figures, not anyone real.

The window shows the doors from the house, with the hauling line in the stage-right wing, and from above: the rope loop, a track for each panel, and the proscenium wall that hides the stack. Beside them are the readings (how far open, speeds, the stagehand's pull, the rope's tension, the energy in motion, the strikes), the menu of what's behind the doors, and the settings.

## Keys

| Key | Action |
| --- | --- |
| `→` (hold) | Haul the doors open |
| `←` (hold) | Haul the doors shut |
| `↑` / `↓` | More or fewer panels each side (2 to 6; rehangs the doors shut) |
| `W` / `Shift+W` | Heavier or lighter panels |
| `F` / `Shift+F` | More or less track friction |
| `S` / `Shift+S` | A stronger or weaker stagehand |
| `B` / `Shift+B` | Livelier or deader bumpers |
| `P` / `Shift+P` | The next or previous thing behind the doors |
| `R` | Shut the doors at once |
| `Space` | Pause or resume |
| `T` | Slow motion |
| `F1` or `?` | Show or hide the keyboard shortcuts |
| `Alt+F4` | Exit |

## Running it

`bin\package.ps1` builds **`dist\Big Doors.exe`**, a single, self-contained program for 64-bit Windows 10 or 11. It needs nothing else installed, so you can copy it anywhere or send it to a friend. Windows SmartScreen may warn about an unrecognized app the first time it runs, because the exe isn't code-signed: choose **More info**, then **Run anyway**.

The app looks and behaves like a Windows app. It uses Fluent (WinUI 3) controls, follows your light or dark mode and accent color from **Settings > Personalization > Colors** (and switches live when you change them), and has Windows 11's rounded corners. It has a menu bar, opens **Keyboard Shortcuts** on `F1`, closes with `Alt+F4`, and remembers its window size and position between runs. It's in US English.

## Building

You need Qt 6 from [MSYS2](https://www.msys2.org)'s UCRT64 environment. In an MSYS2 shell, install it once:

```sh
pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base,qt6-declarative,qt6-static}
```

Then, in PowerShell from the project folder:

```powershell
bin\build.ps1               # build into build-win\
bin\test.ps1                # build and run the tests
bin\package.ps1             # build the standalone dist\Big Doors.exe
bin\package.ps1 -Install    # ...and install it with a Start menu shortcut
```

The scripts look for MSYS2 in `C:\msys64` or `D:\msys64`; set `MSYS2_ROOT` if it's somewhere else. `bin\build.ps1` and `bin\test.ps1` use MSYS2's regular (shared) Qt; `bin\package.ps1` uses its static Qt (`qt6-static`) and links everything into the exe: Qt, the compiled QML, the Fluent style and the C++ runtime.

### Command-line options

A normal launch needs none, but for screenshots and for checking the look the exe takes a few:

```powershell
& "dist\Big Doors.exe" --color-scheme light --size 1280x800 --screenshot shot.png
```

`--color-scheme light` or `dark` draws in that mode whatever Windows is set to. `--size` sets the window's size. `--screenshot` saves the window to a PNG once it has settled (after `--settle` milliseconds, 2000 by default) and quits. Big Doors also takes `--prize <key>` (`mystery`, `host`, `car`, `dinette`, `lounge`, `trip` or `empty`) to set what stands behind the doors, and `--open` to start with them hauled open.

## License

See [LICENSE](LICENSE).
