# Mouse actions

What the left and right mouse buttons do in KeeperFX, collected from the
code (mainly `src/front_input.c`, `src/packets_input.c` and the panel button
tables). Useful for anyone mapping the controls to another input device:
touch screens, gamepads, accessibility tools.

*LMB* = left mouse button, *RMB* = right mouse button. "Click" means press
and release; "hold" means keeping the button down; "drag" means holding it
while moving the mouse.

## In the dungeon: the Hand (default cursor)

| Situation | LMB | RMB |
|---|---|---|
| On a creature or an object | pick it up into the Hand | **slap** it |
| On the ground, creatures in the Hand | — | **drop** the first creature in the Hand (again for the next one) |
| On rock or gold | tag the block for digging | — |
| Drag | tag a rectangular area for digging | — |
| RMB while dragging with LMB | — | switch between tagging and untagging |
| On one of your doors | lock / unlock it | — |
| With the *possess* modifier key (Shift) | possess the creature | — |
| With the *query* modifier key (Q) | open the creature's information panel | — |
| Option `right_click_tag_mode_toggle` (keeperfx.cfg) | — | toggle the dig highlight mode |

## A tool or power is selected

RMB cancels any selected tool or power and gives the Hand back.

| Mode | LMB | RMB |
|---|---|---|
| Build a room | click: build; hold or drag: paint / drag an area (depends on the room placement mode) | **cancel** |
| Place a trap or a door | place it | **cancel** |
| Sell | click or drag: sell | **cancel** |
| Power cast on a map tile (Call to Arms, Sight of Evil, Create Imp, …) | release: cast; **hold: charge up the power level** | **cancel** |
| Power cast on a target | release: cast on the target | **cancel** |
| Slap (chosen from the panel) | slap | **cancel** |
| Possess / query (chosen from the panel) | choose a creature | **cancel** |
| Creature information open | query another creature | **close** the panel |

## Possessing a creature

| | LMB | RMB |
|---|---|---|
| First person (Possess) | use the selected ability; hold to repeat abilities that allow it | **leave** the creature |
| Passenger (ride along) | — | **leave**; with a menu open, RMB toggles the creature information |

## Side panel

| Button | LMB | RMB |
|---|---|---|
| Room | select it for building | **go to** the next room of that kind |
| Power | select it | **go to** the next place it is used |
| Trap / door | select it | **go to** the next placed one |
| Creature (by kind or by job) | **pick up** the next one | **go to** the next one |
| Workers / wanderers / fighters | pick up the next one | go to the next one |
| Creature in a battle | pick it up | go to it |
| Event icon (message, letter) | open it | **dismiss** the event |
| Next creature (information panel) | next creature of the player | next creature of the same kind |
| Job list arrows | scroll | scroll |
| Sliders, draggable buttons | drag | — |
| Any open menu window | use its buttons | **close** all menu windows |

## Maps

| | LMB | RMB |
|---|---|---|
| Panel minimap | click: jump there; drag: move the view | **drop** the creature in the Hand at that point |
| Level map (parchment, M) | jump to the point | **close** the map |
| Level lost screen | jump to the point on the map | close the map |

## Other screens

| | LMB | RMB |
|---|---|---|
| Main menu and options | everything | **back** (same as Esc) |
| Video mode button | change the resolution | show the current one |
| Network campaign map | choose a level | clear the choice |
| "Paused" message | click it: continue | — |
| Movies | skip | skip |
| Torture screen | interact | — |
| Observer mode | next player, jump on the map | previous player, close the information |

The mouse wheel scrolls and zooms; with the *query* modifier key it switches
the tabs of the creature information panel.
On a Mac trackpad two fingers move, zoom and rotate the dungeon view (see
[macOS](macos.md#5-run)); on touch screens one finger moves it (hold the finger
still first to tag instead) and two fingers zoom and rotate it (see
[iPad](ipados.md#camera)).

## Actions that need a keyboard

These have no mouse equivalent, which matters on touch-only devices
(default key bindings; they can be changed in the options):

| Action | Key |
|---|---|
| Finish the level after winning or losing | Space (`FinishLevel`); on touch screens the on-screen Finish Level button |
| Leave the torture screen | Space, Enter or Esc; on touch screens the on-screen Finish Level button |
| Leave the campaign map (back to the campaign list) | Esc; on touch screens the on-screen Back button |
| Possess / query with the Hand | Shift / Q held while clicking |
| Camera scroll, rotate, zoom | WASD or arrow keys, Delete / Page Down, Home / End (scrolling also with the mouse at the screen edge, zoom with the wheel; two-finger gestures on trackpads and touch screens) |
