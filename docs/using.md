# Using WaveEQ

## Channels

Every channel with WaveEQ on it appears along the top. Click one to work on it.

- **Name it.** Wave Link doesn't tell plugins what a channel is called. Click the pencil and type the name yourself.
- **Choose Games or Music.** This changes the profiles, the labels on the curve and one of the sliders. Each channel remembers a profile for both.
- **Turn EQ off** to compare with the original sound.

## Simple

| Slider | What it does |
| --- | --- |
| Bass, Voice or Vocals, Treble | Turns that part of the sound up or down |
| Footsteps (games) | Lifts quiet steps and reloads. It backs off as that part of the sound gets loud |
| Harshness (music) | Softens sharp highs, only when they are loud |
| Boom control | Holds back loud bass, such as explosions |

Footsteps, Harshness and Boom control compare the sound with its usual level over roughly the last ten seconds. Give them a moment after a game starts.

## The curve and Advanced

![The Advanced tab](images/advanced.png)

| To | Do this |
| --- | --- |
| Move a band | Drag its dot |
| Change its width | Scroll over the dot |
| Add a band | Double-click the graph |
| Remove one | Right-click its dot |
| Reset a slider | Double-click it |
| Make small steps | Scroll over a slider |

A profile can have up to ten bands. The shapes are bell, low shelf, high shelf and low cut.

## Your own profiles

Change a built-in profile and choose **Save as new**. Right-click one of your own to rename or delete it. Click a star to add a profile to Favourites. **Export** saves the current profile as a `.waveeq` file, and **Import** opens one.

Choosing a different profile drops changes you haven't saved.

## Auto-switch

![The Auto-switch tab](images/auto-switch.png)

Choose **Add games** to see what's open now, your installed games and other apps. If something is missing, choose its `.exe` at the bottom.

The profile you pick at the side is the channel's default. A listed game's own profile takes over when the game comes to the front, and the default returns when the game closes.

- Switching to another app while a game is open changes nothing.
- While a game's profile is in use, your default has a red outline in the list.
- If you pick a profile during a game, it takes over until that game closes, and it becomes the new default.
- If you adjust a game's profile and save it while the game is open, that game uses your version from then on.
- Unsaved changes are never thrown away. The channel waits for you to save or undo them.
- It works on every game channel marked **Auto** at the top, whichever view is showing and even with the window closed. Untick the box on channels such as voice chat.
- A channel you turned off stays off.
- Click a game's name to rename it or point it at a different `.exe`. Its name turns red while it's in front.
