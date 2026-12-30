# Profiles and files

## Built-in profiles

| Games | For |
| --- | --- |
| Competitive FPS | Steps and reloads forward, explosions held back |
| Footsteps | The strongest lift for quiet movement |
| Immersive | Deep low end and open highs for story games |
| Racing | Engine body and tyre noise, less wind hiss |
| Open world | Driving, dialogue and the odd shoot-out |
| Dialogue | Clear characters over music and effects |
| Night mode | Quiet details up, sudden bangs down |
| Flat | No change |

| Music | For |
| --- | --- |
| Warm | Fuller low mids and a soft top |
| Bass boost | Extra weight, clear of vocals |
| Vocal focus | Singers and podcasts to the front |
| Rock and metal | Punchy drums and guitars without the sting |
| Electronic | Deep sub, clean middle, crisp hats |
| Acoustic | A light touch for strings, piano and voice |
| Late night | Full sound at low volume, with peaks held down |
| Flat | No change |

They are defined in [`src/profiles.hpp`](../src/profiles.hpp).

## Where things are saved

| What | Where |
| --- | --- |
| Your profiles, favourites and games | `%APPDATA%\WaveEQ\settings.txt` |
| Each channel's name, profile and changes | Wave Link, with the rest of its settings |

To move to another PC, copy `settings.txt` across while Wave Link is closed.

## File format

A `.waveeq` file is UTF-8 text with two lines: `WaveEQ profile 1`, then one line of tab-separated fields.

| Field | Meaning |
| --- | --- |
| 1 to 3 | ID, name, note |
| 4 | `0` for games, `1` for music |
| 5 to 7 | Bass, voice, treble, from -8 to 8 dB |
| 8 | Footsteps, 0 to 10 dB (games only) |
| 9 | Harshness, 0 to 10 dB (music only) |
| 10 | Boom control, 0 to 12 dB |
| Then groups of 4 | Shape, frequency in Hz, gain in dB, Q |

Shapes are `0` bell, `1` low shelf, `2` high shelf and `3` low cut. Fields 5 to 10, and each frequency, gain and Q, are stored in thousandths: 3.5 dB is `3500` and 220 Hz is `220000`. Values outside the allowed range are limited when the file is read.
