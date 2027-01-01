# WaveEQ

A game and music equalizer for [Elgato Wave Link](https://www.elgato.com/) on Windows. Put it on each channel, then control all of them from one window.

![WaveEQ with the Competitive FPS profile on a game channel](docs/images/game.png)

## What it does

- **Game and music profiles.** Sixteen built in, eight of each. Change one and save it as your own.
- **An EQ that reacts.** Footsteps are lifted only while the game is quiet. Bass and sharp highs are held back only when they get loud. The solid line shows the quiet sound and the dashed line the loud one.
- **Every channel in one window.** Give games one profile and music another without opening each plugin.
- **Switches with your games.** Pick from your installed games, and its profile takes over while it's open. Your default returns when it closes. Music channels are never touched.
- **Clean when flat.** The Flat profile passes audio through bit for bit.

| Music | Add games |
| --- | --- |
| ![A music channel with a saved profile](docs/images/music.png) | ![The list of installed games, using sample data](docs/images/add-games.png) |

## Install

You need 64-bit Windows 10 or 11 and Wave Link 3 or later, the versions that load VST3 plugins.

1. Download `WaveEQ.zip` from [Releases](../../releases) and unzip it.
2. Close Wave Link fully, including its icon by the clock.
3. Copy the whole `WaveEQ.vst3` folder into `C:\Program Files\Common Files\VST3`.
4. Open Wave Link and add WaveEQ to each channel you want to shape.

It starts on Flat, so nothing changes until you pick a profile. The plugin isn't code-signed, so Windows may warn you about it.

## Status

This is an early version. The audio engine and the window are tested on every change, but WaveEQ has had little use inside Wave Link so far. The built-in profiles were set by calculation and haven't been tuned by ear yet. See [what's known not to work](docs/troubleshooting.md#known-limits).

## Docs

- [Using WaveEQ](docs/using.md)
- [Profiles and files](docs/profiles.md)
- [Troubleshooting](docs/troubleshooting.md)
- [How it works](docs/how-it-works.md)
- [Building and testing](docs/building.md)
- [Contributing](CONTRIBUTING.md) and [changes](CHANGELOG.md)

## Privacy

WaveEQ never connects to the internet. It checks which program is in front so it can switch profiles, and it reads the lists of installed games that launchers keep on your PC. [Details](docs/how-it-works.md#what-it-reads-on-your-pc).

## Licence and credits

WaveEQ is free software under the [GNU AGPL v3](LICENSE.md). If you share a changed version, you must share its source too.

The filters come from [ZL Equalizer 2](https://github.com/ZL-Audio/ZLEqualizer) by zsliu98, also AGPL v3. WaveEQ also uses [Highway](https://github.com/google/highway) and Steinberg's [VST 3 SDK](https://github.com/steinbergmedia/vst3sdk). Their notices are in [licences](licences).

WaveEQ is a separate project. It isn't made or endorsed by Elgato, ZL Audio or Steinberg. VST is a registered trademark of Steinberg Media Technologies GmbH.
