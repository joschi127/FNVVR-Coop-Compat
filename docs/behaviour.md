# Behaviour of FNVVR-Coop-Compat's changes

What a player sees and does with each change of FNVVR-Coop-Compat compared to New Vegas Co-op, why it was changed,
its settings and its test state. Decisions with alternatives are in [adr/](adr/README.md). Version strings:
`<upstream>+fnvvr.<n>` (`src/version.h`).

## Reviving, dragging, giving a Stimpak

- **Controls:** hold Activate next to a downed friend to revive them; tap it to drag them, tap again to let go. The
  game's Grab still drags too. Hold Activate at a hurt friend to give a Stimpak.
- **Gamepads and VR controllers work.** The original read keyboard and mouse only (xNVSE's `IsControlPressed`), so a
  gamepad, and VR controllers that FNVVR passes to the game as a gamepad, could never hold Activate. Now the gamepad
  input the game binds to the control counts as well.
- **Prompts name the right button:** the key or gamepad button bound to the control, or, when a mod renames the
  game's controls (FNVVR in VR: "the A button"), the same name the game's own texts use.
- **Why tap to drag:** FNVVR uses the grip for its own physics grab and never passes the game's Grab on, so in VR
  dragging was impossible.
- Tested: revive both ways with a gamepad and with VR controllers (two PCs); drag by tapping (two PCs).

## Dragging

The dragged friend is **held at arm's length**: they stay where they lie as long as the dragger is closer than an
arm's length. When the dragger walks further away, the friend is pulled along the line between both, at arm's
length. Walking backwards, as people drag, keeps the friend in front and in view; walking forwards, they follow
behind; stepping sideways, they follow sideways. Short steps and turning on the spot do not move them.

| Setting (`NVCoop.ini`, `[Coop]`) | Default | Meaning |
|---|---|---|
| `DragDistanceFront` | 30 | Arm's length while the friend lies in front of the dragger (where they face), game units (1 unit ≈ 1.4 cm) |
| `DragDistanceBack` | 70 | Arm's length while the friend lies behind the dragger (the original distance) |

At the sides the arm's length lies in between (50 with the defaults). The dragged player's own setting counts. Height
follows on stairs. Dragging stays within one place: when both are more than 400 units apart or in different places
(a door, fast travel), the dragger lets go and the friend's bleed-out runs again.

Through a door: the dragger lets go when the door loads the other place; New Vegas Co-op then brings the friend
through the door as it does for every player, and they arrive standing (seen in game). That fits fleeing from a
fight to a safe place and is kept.

Decision and alternatives: [ADR 0001](adr/0001-drag-at-arms-length.md). Test state: tested in game (host in VR,
friend flat), the defaults feel right; to watch: turning the head in VR.

## Quick start

Quick start is offered once the player has stood up in Doc Mitchell's house (tutorial stage 55), not right after
waking up. Name, sex and face are chosen in the intro as usual; the rest of the house is skipped, and the
"finish your character" menu follows outside. Before, the first-person camera stayed rolled sideways (also flat) and
the third-person view was locked, kept in saves. Tested.

## Main menu

- Join Co-op: "The last IP address" comes first when `JoinAddress` is set. Tested.
- Host Co-op: "Steam friends, and by IP address" comes first. Tested.

## Name plates and chat above heads in VR

- **What:** the name plates over friends (`NVCoopMark0..3`, also "DOWNED") and the chat above heads
  (`NVCoopAbove0..4`) also carry their place in the world: the tile traits `user2` to `user4` hold the anchor
  (name plates 150 units above the character as on the flat screen, chat 125, below the name as on the flat screen), `user5` is 1 while it should be shown, `user6` = 1 marks
  a name plate as a person's. Text and colour are set as well. This is written also while the friend is off the
  flat screen, but only in the player's place (same interior, or both outside in the same world). Name plates have
  no distance limit (FNVVR keeps far ones at 20 m in the friend's direction), chat above heads the flat 3500 units.
- **Why:** the flat game projects the plate with the flat camera; in VR that puts it beside the friend and without
  depth (FNVVR run c34). FNVVR reads these traits and draws the tile at its place in each eye, and its compass
  shows a mark for each friend. The interface is general and described in FNVVR's
  [docs/hud-world-tiles.md](https://github.com/joschi127/FNVVR/blob/coop-compat/docs/hud-world-tiles.md); FNVVR
  [ADR 0003](https://github.com/joschi127/FNVVR/blob/coop-compat/docs/adr/0003-coop-markers-in-vr.md).
- **Flat game:** unchanged; the game itself does not read these traits. A script call is made only when a plate
  appears, disappears, changes its text or moves by more than one unit.
- **Settings:** none (the flat plates still follow `bFriendMarkers`).
- **Test state:** not yet tested in game.

## Talking with a VR gesture

With FNVVR (VR mod) set to `d3d9.vrVoiceGesture = toggle` or `hold`, the right hand at the Pip-Boy and A switches
talking on and off, or talks while A is held. FNVVR only reports the wish through its export `FNVVR_VoiceGesture`
(see FNVVR's docs/voice-gesture.md); this mod asks for it each frame. While FNVVR reports the gesture, the
gesture decides instead of `iVoiceChatMode` (open mic is ignored, so toggling can mute it); the push-to-talk key
(`iVoiceChatKey`) still works, and the talking sign shows while talking. Voice chat itself must be on
(`bVoiceChat = 1`). Without FNVVR, or with the gesture off, nothing changes. The log says once which of the two
decides ("Voice: FNVVR's voice gesture switches talking ...").
Muting by the gesture shows "x Muted x" for two seconds in the chat line, where talking shows "((( Talking )))"
(fnvvr.13; fnvvr.12 used a game message, which looked different from the talking sign, headset session h19). Typing a
chat message comes first. With `hold` that is each time A is let go.

## A VR player's arms and head

Others see where a VR player's hands and head are: their character points, waves, aims sideways and looks around
as they do in the headset, while walking, sneaking and the rest stay the game's animations. Needs FNVVR (VR mod)
with its export `FNVVR_BodyPose` on the VR player's PC and this build on the PCs that should see it (the
original New Vegas Co-op ignores it). The arms blend back to the animation while the character is down, sits, plays
an animation of its own, or is far away. While the character sneaks, the hands go down with its crouch, so that they stay at its
body (the VR player usually stands taller than the crouched character).

| Setting (`NVCoop.ini`, `[Coop]`) | Default | Meaning |
|---|---|---|
| `ArmSync` | 1 | 0: neither send this player's arms nor take others' (from the next join) |
| `ArmSyncRange` | 3000 | Arms and heads move only on characters closer than this, game units |
| `ArmSyncBodyTurn` | 60 | Degrees (10 to 75) the VR player's head turns against their character's body before the body turns along |

The VR player's character keeps its body still while the head turns (FNVVR turns the game's heading with the head);
the body follows once the head turns farther than `ArmSyncBodyTurn`, and faces the look while walking. Only while
someone takes the arms; otherwise the character faces the look as without this build.

To check it alone: `fakefriend ... arms` stands facing you and shows a series of named poses (its log says which,
"Arms: now pointing to his left with the left hand"); `fakefriend ... mirror` sends your own arms back as a mirror
image. Decision and alternatives: [ADR 0002](adr/0002-arm-sync.md). Test state: unit tests; FNVVR's emulator with the
fake friend in both modes (all poses and the mirror as expected); headset sessions h17 and h17b with the fake friend
passed; a test with two players is pending.

## Testing with fakefriend

[tools/coop_test.py](../tools/coop_test.py) runs co-op without a second person or game copy: it sets `NVCoop.ini`
for automatic hosting (`Mode=host`, `AutoApproveJoins=1`, `IpHosting=1`) and restores it byte for byte afterwards,
waits for "Hosting" and "joined" in `NVCoop.log`, and starts `fakefriend` (built with the mod, `tools/fakefriend`)
joining this PC by IP. Load a save past the intro; co-op starts hosting within seconds. Works with the flat game
and with FNVVR (headset or emulator); FNVVR-Test-Bridge (game commands) and FNVVR's VR test channel can drive the
rest. Used in FNVVR's emulator runs since c34.

## Other players' conversations (talk log)

When another player talks to someone nearby, their chosen answer shows in the talk log first, marked with `>`
(`> JOSH: Who are you?`), and the reply follows a moment later with its voice. The original New Vegas Co-op showed
both at once (the host learns the chosen answer only when the reply starts), so the reply was read first.

| Setting (`NVCoop.ini`, `[Coop]`) | Default | Meaning |
|---|---|---|
| `iTalkLogReplyLead` | 1000 | Milliseconds (0 to 3000) the chosen answer shows alone before the reply follows; 0: both at once |

Test state: built 2026-11-29 after the first real game for two (the answer seemed to come after the reply); not yet
tested in game.

## Weather

The original New Vegas Co-op syncs the game clock but not the weather, so each player's game picks its own (a weather
mod such as Desert Natural Weathers makes it obvious). Now guests follow the host's weather: the host's game reads its
sky about once a second and sends the weather at once when it changes, and again every 5 seconds; indoors it sends
nothing. A guest who is outdoors in the same worldspace as the host takes it with the game's `ForceWeather` (or
`SetWeather`, a fade, when the host's sky is fading from the weather the guest has), at most once every 2 seconds, as
an override, so the guest's region does not change it back. The override is released again (`ReleaseWeatherOverride`)
when co-op ends, before a save loads, on the way to the main menu, when the guest is in another worldspace than the
host, or when the setting is turned off.

| Setting (`Data\config\NVCoop.ini`, `[Settings]`) | Default | Meaning |
|---|---|---|
| `bWeatherSync` | 1 | 0: the host does not send its weather and a guest does not follow it (an override already set is released) |

Known risk: a guest who saves while following the host's weather may keep that weather in the save as an override
(not verified whether the game saves it); the console command `ReleaseWeatherOverride` gives the region its weather
back. Test state: built 2026-11-29, not yet tested in game.

## Timed autosave

The game autosaves only at doors, fast travel, waiting and sleeping, so a long stretch outdoors can go unsaved. Now
the host, or a player without co-op, also saves every few minutes into rotating slots `Autosave timed 1`,
`Autosave timed 2`, ... (`iAutosaveSlots` of them, starting after the newest one in the saves folder), with a short
"Autosaving..." note. Every save the game reports (manual, quick, door, these) starts the wait again, and after a save
loads or a new game starts it waits at least a minute. It saves only when nothing is going on: the world is loaded, no
loading screen, no menu, no dialogue, not in VATS, no sleep or wait, no scene holding the controls, the player is
neither dead nor down nor in combat, no friend is down, co-op is not waiting for a player to load, and no linked save
is pending; otherwise it looks again every 3 seconds (logged once if that goes on for more than 5 minutes). Guests never
run it: when the host saves, they get their linked copy `Co-op - <host> - Autosave timed N` as with any host save.

| Setting (`Data\config\NVCoop.ini`, `[Settings]`) | Default | Meaning |
|---|---|---|
| `iAutosaveMinutes` | 5 | Minutes (0 to 60) between timed autosaves; 0: off |
| `iAutosaveSlots` | 3 | Number of `Autosave timed N` slots (1 to 10) used in turn |

The settings are not in the MCM menu; they are written into the file when it is first made, otherwise add them by
hand. If the game does not report the save (it refused), the next try is a full interval later. Test state: built
2026-11-30, not yet tested in game.
