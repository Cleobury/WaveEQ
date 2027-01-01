# How it works

WaveEQ is a VST3 plugin written in C++20. It draws its own window with GDI+ and needs no extra runtime.

| File | Job |
| --- | --- |
| [`plugin.cpp`](../src/plugin.cpp) | The VST3 side: audio, saving, telling the mixer about changes |
| [`engine.hpp`](../src/engine.hpp) | The audio engine, built on ZL Equalizer's filters |
| [`profiles.hpp`](../src/profiles.hpp) | Profiles, their text form and the drawn curve |
| [`shared.hpp`](../src/shared.hpp) | What all copies share: channels, your profiles, game rules |
| [`apps.hpp`](../src/apps.hpp) | Finding installed games and apps |
| [`view.hpp`](../src/view.hpp) | The window |

## One window for every channel

Wave Link loads every copy of a plugin in the same process. Each copy adds itself to a shared list, and any window can read or change any channel on it. In a mixer that keeps plugins in separate processes, each window would show only its own channel.

When a channel changes, its copy tells the mixer through a hidden "Settings changed" parameter, so the mixer knows to save.

## Audio

Each channel has up to ten bands and three tone sliders as fixed filters, plus up to three *movers*. A mover is a ZL dynamic filter that listens to one part of the sound:

| Mover | Listens to | Quiet | Loud |
| --- | --- | --- | --- |
| Footsteps | around 2.8 kHz | lifted | no change |
| Harshness | around 3.5 kHz | no change | cut |
| Boom control | below 150 Hz | no change | cut |

A mover compares the level with the median of a fading history, about ten seconds long. That way it works at any game volume. Near-silence isn't added to the history.

- **Switching** crossfades between two complete filter chains over 30 ms, so it doesn't click.
- **Loud peaks** are turned down when boosts would take them past full scale. This is off when the profile is flat.
- **The audio thread** never waits for the window. If settings are being changed at that instant, it picks them up on the next block.

## Matching games

WaveEQ checks the program in front about once a second. It looks for a game in this order:

1. the exact `.exe` path you chose;
2. the closest matching game folder, which is how installed games are stored;
3. a file name alone, used by the built-in list;
4. a chosen `.exe` that has since moved, if its name matches only one entry.

Unreal Engine games start through a small launcher. When you choose one, WaveEQ looks for the real `-Shipping.exe` in the folders below it.

When a match comes to the front, each channel remembers its default and takes the game's profile. WaveEQ then checks that the game is still running, and restores the default once it isn't. The default is saved with the channel, so closing Wave Link during a game is safe.

## What it reads on your PC

- The path of the program in front, and of programs with open windows when you choose **Add games**.
- Steam's library files, Epic's manifests, the GOG and Ubisoft registry entries, and `XboxGames` folders.
- Shortcuts in your Start menu and on your desktop.

It writes only `%APPDATA%\WaveEQ\settings.txt` and profiles you export. It has no networking code.
