# Console

`` ` `` opens and closes it, `bind <key> toggleconsole` gives it another key. It takes commands and variables, several on a line with `;` between them, and it completes their names.

| Typed | What it does |
|---|---|
| `help`, `help <name>` | all commands and variables, or one |
| `find <text>` | those with the text in their name or description |
| `<variable>` | shows it, an on/off one is switched |
| `<variable> <value>` | sets it |
| `toggle <variable>` | between 0 and 1 |
| `reset <variable>` | back to its default |
| `alias <name> "<commands>"` | a name for a few commands |
| `alias`, `alias <name>`, `unalias <name>` | shows them all or one, removes one |
| `exec <file>` | runs a file's commands |
| `clear` | clears the output |
| `echo <text>` | prints the text, for your own files and aliases |
| `say <text>`, `say /<command>` | sends to the chat, as if typed there |
| `connect <host>[:port] [password]` | goes to a server, the port is 7777 without one |
| `nick`, `nick <name>` | shows your name, sets it for the next connection: `nick Name; reconnect` |
| `disconnect`, `reconnect` | leaves the server, leaves it and joins again |

`bind` and the rest of the keys' commands are in [binds.md](binds.md).

## Lines

| Typed | What it is |
|---|---|
| `r_grass 1; r_ao gtao` | two commands |
| `r_grass 1 // greener` | a comment after the command |
| `// text`, `# text`, `; text` | a comment |

Inside quotes `;` and `//` are plain text.

`nick`, `connect`, `disconnect` and `reconnect` need the game started for a server, single player has no network. A text with a `;` or a `//` goes in quotes: `say "hi ;)"`.

## Files

They are in `GTA San Andreas User Files` in your documents, plain text whose lines run as if typed in the console.

| File | What it's for |
|---|---|
| `console.cfg` | the variables, the aliases and the binds. It runs at the start, and the game writes it over at every change, so your own lines don't stay in it |
| `autoexec.cfg` | yours: it runs once, when the game has loaded. The game never writes it |
| any other `.cfg` | runs with `exec <file>` |

Without `console.cfg` everything is at its default, the keys too. The original's `gta_sa.set` is neither read nor written.

## Variables

The names' beginnings tell what they are about:

| Name | About |
|---|---|
| `cl_` | the client |
| `r_` | graphics |
| `snd_` | sound |
| `vid_` | the screen and the window |
| `m_` | the mouse |
| `joy_` | the joypad |
| `con_` | the console's window |
| `dbg_` | debugging, most are only in the Debug and Mixed builds |

`find r_` lists the graphics', and so on. `help <name>` shows a variable's values and default.

| Variable | What it does |
|---|---|
| `cl_showfps` | fps counter |
| `cl_multiprocess` | lets several copies of the game run at once |
| `cl_fps_max_menu` | the most frames a second in the menu, 0 (the default) for the display's refresh rate |
| `cl_fps_max_unfocused` | the most when another window has the focus, 60 by default, 0 for no limit of its own |
| `cl_reflex` | NVIDIA Reflex |
| `cl_charset` | the charset of the servers' texts |
| `cl_connect_interval` | milliseconds between the attempts to connect to a server, 150 to 3000 |
| `cl_custommodels` | joins as 0.3.DL instead of 0.3.7, from the next connection on, off by default. The servers' own models are downloaded into `SAMP\cache` in the user files |
| `cl_remote_tickrate` | how often a second the remote players are updated |
| `vid_windowed`, `vid_borderless`, `vid_topmost` | the window |
| `dbg_overlay` | frame times, memory, pools, culling |
| `dbg_draw_collision` | the collision around as lines, Debug and Mixed only |
| `dbg_draw_sync` | where the players' last sync packets have them, in pink: a ped's collision spheres, a box for the vehicle one drives. Debug and Mixed only |
| `dbg_draw_aim` | where the players' cameras look by their last aim packets, a short red ray from the head. Debug and Mixed only |
| `dbg_net_lag` | milliseconds of lag added, half of them each way. The ping grows only by the half on the way out. Debug and Mixed only |
| `dbg_net_loss` | how many percent of the sync packets are lost, each way. Debug and Mixed only |

The other graphics' and sound's are the ones of the F11 menu.

The game's menu changes these:

| Variable | What it does |
|---|---|
| `snd_volume`, `snd_music_volume` | the effects' volume and the music's, 0 to 1 |
| `snd_bass`, `snd_radio_retune`, `snd_radio_station` | the radio |
| `snd_tracks_mode`, `snd_tracks_autoscan`, `snd_tracks_last` | your own tracks |
| `vid_mode` | the fullscreen resolution: `1920x1080`, or `auto` for the desktop's |
| `vid_adapter` | the display, from 0, after a restart |
| `vid_aspect`, `vid_brightness` | the picture's shape and brightness, 1 is the usual one |
| `cl_fps_max` | the most frames a second, 0 (the default) for no limit |
| `r_draw_distance`, `r_fx_quality`, `r_mipmaps` | graphics |
| `r_antialiasing_mode` | what smooths the edges: `msaa`, `cmaa2`, which finds them in the finished picture, or `taa`, which mixes it with the frames before: the wires, fences and trees don't flicker, but it's a little softer |
| `r_antialiasing_level` | 0 (the default) is off, 1 to 3: 2, 4 or 8 samples with `msaa`, low, medium or high with the others |
| `cl_radar`, `cl_drawhud`, `cl_subtitles`, `cl_map_legend` | what's on the screen |
| `cl_language` | the game's language, `auto` for the system's |
| `cl_save_photos` | keeps the camera's photos |
| `m_sensitivity`, `m_invert_y`, `m_steering`, `m_flying` | the mouse |
| `joy_enable` | play with a joypad |
| `joy_left_invert_x`, `joy_left_invert_y`, `joy_left_swap` | the left stick, the right one's have `right` |

## Aliases

```
alias quiet "snd_reverb 0; snd_echo 0"
quiet
```

An alias may run others, up to 8 deep. What follows its name goes to the end of its last command. It can't have the name of a command or a variable.

A `+` and a `-` alias make a pair for a key, see [binds.md](binds.md).
