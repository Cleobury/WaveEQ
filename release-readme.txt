WaveEQ 0.3.0
A game and music equalizer for Wave Link. One window controls every channel.

INSTALL
1. Close Wave Link completely, including its icon by the clock.
2. Copy the whole "WaveEQ.vst3" folder into C:\Program Files\Common Files\VST3. If you have an
   older WaveEQ, replace it. Your channels, profiles and games stay.
3. Open Wave Link and add WaveEQ to each channel you want to shape.
It starts on Flat, which leaves your sound exactly as it was.

USE
- Channels are along the top. Click the pencil to name one so it matches Wave Link.
- Choose Games or Music for each channel, then a profile.
- Drag a dot to move it. Scroll over a dot to change its width. Right-click removes it.
  Double-click the graph to add one.
- Double-click a slider to reset it. Scroll over it for small steps.
- Right-click one of your own profiles to rename or delete it.
- Auto-switch changes a game channel's profile when a listed game comes to the front. The
  profile stays when you switch to another app. Untick it on channels that shouldn't change.
- Add games lists what's open now, then your installed games, then other apps. If something is
  missing, choose its .exe. Click a game's name to rename it or point it at a different .exe.
- Footsteps, Harshness and Boom control learn each channel's usual level over about ten
  seconds, so give them a moment after a game starts.

YOUR DATA
Your profiles, favourites and games are in %APPDATA%\WaveEQ\settings.txt. Each channel's
settings are saved by Wave Link. WaveEQ checks which program is in front so it can switch
profiles. To list your games it reads the lists kept on this PC by Steam, Epic, GOG, Ubisoft and Xbox,
and your shortcuts. It never connects to the internet.

REMOVE
Take it off your channels, close Wave Link, and delete the WaveEQ.vst3 folder.

LICENCE
Source: github.com/Cleobury/WaveEQ (also in the source folder)
WaveEQ is free software under the GNU Affero General Public License v3 (LICENSE.md). It uses
the filters from ZL Equalizer 2, Copyright (C) 2026 zsliu98, github.com/ZL-Audio/ZLEqualizer.
WaveEQ is a separate project and isn't made or endorsed by ZL Audio or Elgato. If you share
it, share the source folder too. Other notices are in the licences folder.
VST is a registered trademark of Steinberg Media Technologies GmbH.
