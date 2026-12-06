# Big Doors

![Big Doors, hauled part open on a new car](docs/screenshot.png)

A physics simulation of big telescoping stage doors that part at the centre, worked entirely by hand. There is no motor: a stagehand hauls a rope, and the panels run, strike, coast and settle on their own momentum.

Each half of the doors is a row of panels on parallel tracks, the lead panel at the centre furthest upstage. Haul the doors open and the lead panel slides in behind its neighbour until it strikes that panel's bumper and pushes it along, then the pair strike the next, and so on out to the jamb panel, until the whole stack stands in the wings behind the proscenium. Haul them shut and the lead panel runs out from behind the stack, snatching up each panel on its pickup catch in turn. Let go of the rope at any point and the doors coast, slowing on the track's friction, bouncing a little off whatever they hit.

## What's simulated

- **The panels.** Each has its own mass (built of a timber frame and a hard skin, by its area), rolls on carriers with rolling friction, and stands still unless pushed harder than friction holds it.
- **The stops.** Between neighbouring panels: a felt-faced bumper when a panel has run all the way behind the next, and a pickup catch when two panels overlap by only a hand's width. The lead panels stop at the centre, and the jamb panels at the jamb (shut) or the end of the track (open). Each strike bounces back part of its closing speed and flashes on the stage and the plan.
- **The rope.** An endless loop over a pulley at each end of the track, the two lead panels clamped to opposite runs, so one haul parts both halves. It stretches a little, has its own weight, and drags on its pulleys.
- **The stagehand.** Hauls up to their strength, less the faster the rope already runs (their hands can only go so fast), and takes a moment to get a grip.
- **The set.** The doors hang in a show portal: a broad green glitter border edged in gold, with a run of chaser lamps round the opening that chase all the time the window is up. The doors carry a sunburst with confetti stars and a gold star on a medallion, painted across all the panels, so the picture breaks apart as they telescope. The set keeps its own colours whatever the desktop theme.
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
| `Space` | Pause or carry on |
| `T` | Slow motion |
| `?` | Show or hide the shortcuts |
| `Q` | Quit |

## Building

Needs Qt 6 (base, declarative, SVG) and CMake.

```sh
bin/build                                  # into build/
bin/test                                   # the tests, offscreen
cmake --install build --prefix ~/.local    # into the app launcher
```

The doors are about 26 ft wide and 13 ft tall, the panels overlap by about 4¾ in, and the rest (panel weight, friction, the stagehand's pull, the bumpers' bounce) is representative rather than measured from any one set of doors. The set and the picture on the doors are the app's own design.

### Windows

`bin/windows` cross-compiles a Windows build with MinGW in a Fedora container (it needs podman or docker), and zips it as `dist/bigdoors-<version>-windows-x64.zip`. Inside is a portable `Big Doors` folder for 64-bit Windows 10 or later: unzip it anywhere and run `bigdoors.exe`, with nothing to install. The Qt DLLs, plugins and QML modules it needs sit beside it.

On Windows there's no Omarchy theme or language to follow, so the window uses its dark default palette, in English.

## License

See [LICENSE](LICENSE).
