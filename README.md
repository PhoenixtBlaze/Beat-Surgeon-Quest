# Beat Surgeon for Quest

A standalone Quest port of [Beat Surgeon](https://github.com/PhoenixtBlaze/BeatSurgeon) by **PhoenixBlaze0**, for Beat Saber **1.40.8**. Your Twitch chat gets to mess with your gameplay.

The idea, the effects and their settings are Phoenix's work. If you enjoy it, support him on [Twitch](https://www.twitch.tv/phoenixblaze0). Ported by iamgage.

## Install

1. Mod Beat Saber 1.40.8 with ModsBeforeFriday.
2. Download `BeatSurgeon-Quest-1.40.8.qmod` from [Releases](https://github.com/iamgage/Beat-Surgeon-Quest-/releases) and upload it there. It installs what it needs by itself.
3. In game, open **Beat Surgeon** in the mods menu on the left, type your Twitch channel and press **Connect**. No login is needed.

No stream? Turn on **Try every effect in the next map** and play any unranked map.

## Commands

| Command | What it does |
| --- | --- |
| `!rainbow` | Notes cycle through all colors for 30 seconds |
| `!notecolor <left> <right>` | Sets the note colors, by name or hex: `!notecolor hot pink #00ffff` |
| `!ghost` | Hides the cubes for 30 seconds, only arrows are left |
| `!disappear` | Arrows vanish just before you hit them for 30 seconds |
| `!bomb`, `!bmsg <text>` | The next note looks like a bomb and shows the viewer's name or text when you cut it |
| `!faster`, `!superfast`, `!slower` | Changes the song speed for 30 seconds. **Turns scores off for that play** |
| `!flashbang` | A bright white flash of the lights |
| `!surgeon enable`, `!surgeon disable` | Moderators: all commands on or off |
| `!surgeon <command> on`, `off` | Moderators: one command on or off |

Faster and super fast start switched off, like on PC. Commands are blocked on maps ranked on BeatLeader, ScoreSaber or AccSaber, and in multiplayer.

## Not in this version

Chat replies, channel points, bits, follow, sub and raid effects, the supporter features, YouTube chat and Multiplayer+ need Phoenix's backend, so they are left out for now.
