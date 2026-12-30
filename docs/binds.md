# Binds

Every key runs a console command, and that's all there is to the controls: walking, shooting, the chat, the scoreboard. Type these in the [console](console.md):

| Typed | What it does |
|---|---|
| `bind <key> "<commands>"` | the key runs them, several with `;` between them |
| `bind <key>` | shows what it does |
| `bind` | shows all of them |
| `unbind <key>` | it does nothing any more |
| `unbindall` | no key does |
| `bind_defaults` | all as they were at first |

```
bind f3 "cl_showfps"
bind mouse4 "+jump"
bind h "+horn; +group_back"
bind joy1 "+attack"
```

The quotes may be left out if there's one command. The binds are kept in `console.cfg`.

## `+` and `-`

A command with a `+` lasts while the key is down, and the game runs its `-` one when the key goes up. `+forward` walks until the key is let go, `-forward` stops. Any other command runs once, when the key goes down.

Typed in the console `+forward` lasts until `-forward`.

An alias can be such a pair too:

```
alias +slide "+aim; +duck"
alias -slide "-aim; -duck"
bind mouse5 "+slide"
```

## The menu

The controls menu changes the same binds. A key it gives to an action is taken from the others of the same place (on foot, in a car), and what else the key does stays. It keeps two keys of the keyboard, a mouse button and a joypad button for each action. The console has no such limits.

Its "restore defaults" resets the game's actions only.

## Actions

On foot:

| Command | Action | Default |
|---|---|---|
| `+forward` | walk forward | `up` `w` |
| `+back` | walk back | `down` `s` |
| `+left` | walk left | `left` `a` |
| `+right` | walk right | `right` `d` |
| `+sprint` | sprint | `space` `joy2` |
| `+jump` | jump, climb | `shift` `rctrl` `joy3` |
| `+duck` | crouch | `c` `joy10` |
| `+walk` | walk slowly | `alt` |
| `+attack` | fire, punch | `kp_0` `ctrl` `mouse1` `joy1` |
| `+attack2` | secondary fire | `backslash` `joy7` |
| `+aim` | aim the weapon | `del` `capslock` `mouse2` `joy8` |
| `+next_weapon` | next weapon | `e` `kp_enter` `mwheeldown` `joy6` |
| `+prev_weapon` | previous weapon | `q` `kp_dot` `mwheelup` `joy5` |
| `+zoom_in` | zoom in with a scope or the camera | `pgup` `x` `mwheelup` `joy3` |
| `+zoom_out` | zoom out with a scope or the camera | `pgdn` `z` `mwheeldown` `joy2` |
| `+use` | get in or out of a car, sa-mp's enter key | `enter` `f` `joy4` |
| `+action` | sa-mp's action key on foot | `tab` `joy7` |
| `+yes` | yes, sa-mp's yes key | `y` `joy14` |
| `+no` | no, sa-mp's no key | `n` `joy16` |
| `+group_forward` | the group moves forward | `g` `joy13` |
| `+group_back` | the group moves back, sa-mp's ctrl back key | `h` `joy15` |
| `+camera` | change the camera's view | `v` `home` `joy9` |
| `+look_behind` | look behind on foot | `kp_1` `mouse3` `joy11` |
| `+look_left` | turn the camera left | `kp_4` |
| `+look_right` | turn the camera right | `kp_6` |
| `+look_up` | turn the camera up, with the joypad controls | `kp_2` |
| `+look_down` | turn the camera down, with the joypad controls | `kp_8` |
| `+center_camera` | the camera goes behind the player, with the joypad controls | `hash` |

In a vehicle:

| Command | Action | Default |
|---|---|---|
| `+accelerate` | accelerate | `w` `joy2` |
| `+brake` | brake, reverse | `s` `joy3` |
| `+steer_left` | steer left | `a` `left` |
| `+steer_right` | steer right | `d` `right` |
| `+steer_up` | lean forward, a plane's nose down | `up` |
| `+steer_down` | lean back, a plane's nose up | `down` |
| `+handbrake` | handbrake | `space` `rctrl` `joy8` |
| `+horn` | horn, siren | `capslock` `h` `joy10` |
| `+submission` | vehicle missions, sa-mp's submission key | `2` `kp_plus` `joy11` |
| `+vehicle_attack` | fire from a vehicle | `rctrl` `alt` `mouse1` `joy1` |
| `+vehicle_attack2` | secondary fire from a vehicle | `ctrl` `kp_0` `joy7` |
| `+vehicle_look_left` | look left in a vehicle | `q` `joy5` |
| `+vehicle_look_right` | look right in a vehicle | `e` `joy6` |
| `+vehicle_look_behind` | look behind in a vehicle | `mouse3` |
| `+mouse_look` | look around with the mouse where it steers | `mouse2` |
| `+turret_left` | turn a turret left | `kp_4` |
| `+turret_right` | turn a turret right | `kp_6` |
| `+turret_up` | turn a turret up, tilt a jump jet's nozzles | `kp_2` `end` |
| `+turret_down` | turn a turret down, tilt a jump jet's nozzles | `kp_8` `del` |
| `+radio_next` | next radio station | `ins` `4` `mwheelup` `joy13` |
| `+radio_prev` | previous radio station | `del` `r` `mwheeldown` `joy15` |
| `+radio_skip` | next track of the user track player | `f5` |

The vehicles use `+use`, `+camera` and `+yes` too.

SA-MP and the game itself:

| Command | What it does | Default |
|---|---|---|
| `chat_open` | open the chat input | `t` |
| `chat_toggle` | open or close the chat input | `f6` |
| `chat_pageup` | scroll the chat up | `pgup` |
| `chat_pagedown` | scroll the chat down | `pgdn` |
| `chat_mode` | hide the chat, then the hud too, then show both | `f7` |
| `scoreboard` | open or close the list of players | `tab` |
| `deathwindow` | show or hide the list of kills | `f9` |
| `screenshot` | take a screenshot | `f8` |
| `change_class` | choose the class again after the next death | `f4` |
| `showhelp` | show sa-mp's keys | `f1` |
| `toggleconsole` | open or close the console | `grave` |
| `+netstats` | show the connection's statistics | `f5` |
| `+netstats_server` | show the server's network statistics | `f10` |

As in SA-MP, `scoreboard`, `chat_toggle`, `chat_mode`, `chat_pageup`, `chat_pagedown`, `deathwindow` and `screenshot` run when the key goes up, so `tab` held to aim doesn't open the scoreboard. The others run when it goes down.

## Keys

| Key | Name |
|---|---|
| letters, digits, signs | themselves, by the unshifted character: `w`, `4` |
| some signs | `grave` (the one left of `1`, on any layout) `space` `semicolon` `quote` `hash` `equals` `comma` `period` `slash` `backslash` `apostrophe` `lbracket` `rbracket` `minus` `plus` |
| functions | `f1` to `f12` |
| arrows | `up` `down` `left` `right` |
| editing | `ins` `del` `home` `end` `pgup` `pgdn` `backspace` `enter` `tab` |
| modifiers | `shift` `rshift` `ctrl` `rctrl` `alt` `ralt` `win` `rwin` `menu` |
| locks | `capslock` `numlock` `scrolllock` `pause` |
| numeric keypad | `kp_0` to `kp_9` `kp_dot` `kp_enter` `kp_plus` `kp_minus` `kp_star` `kp_slash` |
| mouse | `mouse1` left, `mouse2` right, `mouse3` middle, `mouse4`, `mouse5`, `mwheelup`, `mwheeldown` |
| joypad | `joy1` to `joy16` |

`esc` and `f11` (the settings menu) can't be bound. If no key has `toggleconsole`, `grave` opens the console anyway, so `unbindall` can't lock you out of it.

The joypad's buttons, on an Xbox and a PlayStation one:

| Name | Xbox | PlayStation |
|---|---|---|
| `joy1` | B | circle |
| `joy2` | A | cross |
| `joy3` | X | square |
| `joy4` | Y | triangle |
| `joy5`, `joy6` | LT, RT | L2, R2 |
| `joy7`, `joy8` | LB, RB | L1, R1 |
| `joy9` | back | select |
| `joy10`, `joy11` | the sticks | L3, R3 |
| `joy12` | start | start |
| `joy13` to `joy16` | up, right, down, left | up, right, down, left |

## When they don't run

While you type in the chat or a dialog is open only `f1` to `f12`, `pgup`, `pgdn` and the joypad run, and `tab` over a dialog. In the pause menu only `f1` to `f12` do. In the console and in the text fields of the F11 menu none does, but the key of `toggleconsole` closes the console.
