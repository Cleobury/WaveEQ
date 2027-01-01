# Troubleshooting

**WaveEQ isn't in Wave Link's list.** Check that `C:\Program Files\Common Files\VST3\WaveEQ.vst3` is a folder with `Contents` inside it. Close Wave Link fully, including its icon by the clock, then open it again.

**Nothing sounds different.** New channels start on Flat. Pick a profile, and check that the button at the top right says "Turn EQ off", not "EQ is off".

**The profile doesn't change with my game.** Open Auto-switch and check that:

1. the box at the top is ticked for this channel;
2. the game is in the list;
3. the channel has no unsaved changes;
4. you didn't pick another profile during this game. If you did, it holds until the game closes.

If the game's name isn't red while it's running, click the name and choose a different `.exe`. **Add games** also shows what is open now, which is a quick way to find the right one.

**It's too much.** Lower Footsteps first, then Treble. Those two make the most difference to harshness in games.

**The sound dips on loud moments.** When boosts would go past full scale, WaveEQ turns that moment down instead of letting it clip. Lower the boosted bands.

## Reporting a problem

Choose **Copy report** at the bottom right and paste it into a [new issue](../../../issues). Read it first: it includes your channel and profile names and the program that was in front.

## Known limits

- Windows only. It has had little testing inside Wave Link itself.
- Stereo and mono only. There is no surround or spatial audio.
- Wave Link doesn't share channel names, so you type them once.
- It isn't yet confirmed that Wave Link brings channel settings back after a restart.
- Finding GOG, Ubisoft and Xbox games hasn't been tested on a real library.
- There are no Stream Deck buttons yet.
