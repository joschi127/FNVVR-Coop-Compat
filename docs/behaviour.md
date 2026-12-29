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
  a name plate as a person's, and on name plates `user7` holds that friend's health, current / max health from 0 to
  1 (`-1` until their health is known; fnvvr.17), so that FNVVR can show it (a small bar at the plate and at the
  friend's compass mark). Text and colour are set as well. This is written also while the friend is off the
  flat screen, but only in the player's place (same interior, or both outside in the same world). Name plates have
  no distance limit (FNVVR keeps far ones at 20 m in the friend's direction), chat above heads the flat 3500 units.
- **Why:** the flat game projects the plate with the flat camera; in VR that puts it beside the friend and without
  depth (FNVVR run c34). FNVVR reads these traits and draws the tile at its place in each eye, and its compass
  shows a mark for each friend. The interface is general and described in FNVVR's
  [docs/hud-world-tiles.md](https://github.com/joschi127/FNVVR/blob/coop-compat/docs/hud-world-tiles.md); FNVVR
  [ADR 0003](https://github.com/joschi127/FNVVR/blob/coop-compat/docs/adr/0003-coop-markers-in-vr.md).
- **Flat game:** unchanged; the game itself does not read these traits. A script call is made only when a plate
  appears, disappears, changes its text, moves by more than one unit or its health changes by half a percent (the
  friend's health arrives at most 5 times a second, `PlayerHealth`; no protocol change).
- **Settings:** none (the flat plates still follow `bFriendMarkers`).
- **Test state:** the place in the world in FNVVR's runs and headset sessions; `user7` in FNVVR's emulator with
  `fakefriend host ... heal` (health 60 of 100: `user7` 0.6), run c116.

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
body (the VR player usually stands taller than the crouched character), and forward as far as the crouch leans the
character forward, so that a stretched arm looks stretched. Sneaking with the sneak button (seated, say), the game lowers the VR player's camera, and with it the head and hands
they send, often further than the character crouches: the hands then go up by as much, so that they stay at the
crouched character's head as well.

| Setting (`NVCoop.ini`, `[Coop]`) | Default | Meaning |
|---|---|---|
| `ArmSync` | 1 | 0: neither send this player's arms nor take others' (from the next join) |
| `ArmSyncRange` | 3000 | Arms and heads move only on characters closer than this, game units |
| `ArmSyncBodyTurn` | 60 | Degrees (10 to 75) the VR player's head turns against their character's body before the body turns along |
| `ArmSyncReach` | 135 | Other players' hands stretched forward from the shoulder, percent (100 to 200; 100 = as sent), at most to the full arm length: seated nobody holds the arm straight, and the character's arm looked bent all the time (user 26.12.) |
| `ArmSyncHandForward` | 0 | Other players' hands moved forward (+) or back (-) on their characters, game units (-30 to 30), on top of the automatic alignment to the head |

The VR player's character keeps its body still while the head turns (FNVVR turns the game's heading with the head);
the body follows once the head turns farther than `ArmSyncBodyTurn`, and faces the look while walking. Only while
someone takes the arms; otherwise the character faces the look as without this build.

The hands are placed relative to the head: while a character stands, the distance from the sent head (the sender's
eyes) to the character's head bone, forward or back, is learned, and the hands go forward or back by as much in any
stance. Before, hands held beside the head were about 12 cm behind the character's head, standing and crouched
(headset session h23).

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
| `bTalkLogHidesSubtitles` | 1 | A line the talk log shows gets no game subtitle as well (in VR it was seen twice: on the talk panel and as the game's subtitle); 0: both |

When the chooser reads their lines aloud (`bDialogueSpeech`, next section), the answer arrives at the click instead
and the reply is not held back.

**No game subtitle besides the talk log (fnvvr.17):** a reply with a voice is said by the NPC's copy on this PC, and
the game adds the subtitle of a said line only when its voice starts, about 0.7 s after the line was asked for, and
looks at the subtitle setting then (run c116, with a diagnostic log of the game's subtitles that was removed again
afterwards: the subtitle was waiting 650 ms after "... says ..."). Up to fnvvr.16 the general subtitle setting was switched off only while the line was asked for, so a guest
still saw each reply twice, on the talk panel and as the game's subtitle below it, often overlapping it (game for two
2026-12-25, guest in VR, host in the conversation). Now the setting stays off until the voice has played for half a
second, at least 1.5 s and at most 4 s after the line (log "subtitles back on (the voice plays, ... ms after the line)");
at once when the pause menu opens (the game saves its settings there) or another line comes. Should the game's
subtitle of that line still come later, it is ended at once (log "... came anyway ...; ended"). Another NPC's
subtitle that would start within that time is not shown either: on the guest the game's general subtitles are off
for 1.5 to 4 s after each line on the talk panel (any subtitle, also of NPCs nearby that are not in the
conversation).

Test state: built 2026-11-29 after the first real game for two (the answer seemed to come after the reply); the
answer first not yet tested in game. No game subtitle besides the talk log: FNVVR's emulator, this PC as the guest of
`fakefriend host ... talk talkline=...` (Easy Pete's greeting with its voice), run c116.

## Chosen dialogue lines read aloud

When a player picks a line in a conversation, it is read aloud with that player's chat voice (Windows' speech, the
`iVoice...` settings) on their own PC and on the other players' PCs, and only then does the NPC answer. The players
can sit side by side and hear each other's headsets, so both PCs start the line at about the same moment and the
answer follows on every PC right after it.

How it works:

- The chooser's click on a line in the list (mouse, laser or gamepad) is held: the game does not see it yet. The line
  as the list shows it, without marks such as `[Speech 50/50]` or `{whispers}`, goes to the other players at once
  (a new `ChosenLine` message; the host passes it on to the others), and both sides start rendering it.
- The chooser's PC plays it `iDialogueSpeechLeadMs` after the click; every other PC plays it
  `iDialogueSpeechLeadMs` after it arrives. The network's delay is not added: on a home network it is a few
  milliseconds.
- When the chooser's line has been said (its rendered length after it started) plus `iDialogueSpeechGapMs`, the game
  gets the held click, so the NPC's answer starts then. It gets the click only if the conversation, its partner and
  the clicked line are still the same and the conversation still waits for a choice; otherwise the click is dropped
  (logged) and the player picks again. While a click is held, further clicks in the list are not taken. A click
  within about 0.6 s after the list appeared goes to the game as before (the game itself ignores clicks for 0.5 s
  then), and so does a click while in combat.
- A line longer than `iDialogueSpeechMaxMs` is said faster (up to three steps of the voice's rate) and, if still too
  long, cut there with a short fade. Silence the voice adds before and after a line is cut off.
- On the other PCs, a line that is rendered late skips what would already have been said, so it stays in step; if
  the NPC's answer arrives while it is still playing, it fades out quickly (30 ms; the fade is written into the
  line's own sound, the volume of the game is not touched).
- The chosen line shows in the talk log (`> JOSH: ...`) on the other PCs when it arrives. The reply is not sent again
  when the answer starts, and the other PCs do not hold the answer back for `iTalkLogReplyLead`: the answer arrives
  when it starts on the chooser's PC. A reply is left out on the other PCs only when its text is the chosen line, so
  when the chooser's click was dropped, their next reply shows as usual.
- Without Windows' speech (or when rendering takes longer than `iDialogueSpeechRenderWaitMs`, or the line can't be
  played), the game gets the click at once, as before. With `bDialogueSpeech = 0` nothing is held and no `ChosenLine` is sent; the other players
  then see the answer first in the talk log as before (`iTalkLogReplyLead`). It works the same for the host and the
  guests. Other players' lines are read aloud only within `iTalkLogRange` of the NPC or of that player's character,
  at a volume and side by where that character stands (as chat lines).

| Setting (`Data\config\NVCoop.ini`, `[Settings]`) | Default | Meaning |
|---|---|---|
| `bDialogueSpeech` | 1 | 1: my chosen lines are read aloud and my game waits for them; 0: as before |
| `bDialogueSpeechOthers` | 1 | 1: other players' chosen lines are read aloud here (within `iTalkLogRange`) |
| `iDialogueSpeechVolume` | 80 | Volume (0 to 100) of chosen lines |
| `iDialogueSpeechLeadMs` | 300 | Milliseconds (0 to 2000) from the click (or from its arrival) to the start: time for rendering |
| `iDialogueSpeechGapMs` | 250 | Milliseconds (0 to 2000) between the end of the line and the answer |
| `iDialogueSpeechMaxMs` | 8000 | Longest line in milliseconds (2000 to 30000); longer ones are said faster or cut |
| `iDialogueSpeechRenderWaitMs` | 1500 | Milliseconds (200 to 5000) the chooser waits for rendering at most, then the game gets the click without speech |

The settings are written into the file when it is first made, otherwise add them by hand.

**Protocol:** the feature changes the timing between players, so the network protocol version is upstream's
plus one: 88 since upstream 0.1.12 (upstream: 87; it was 79 on upstream 0.1.11's 78). The fork's own messages
(`PlayerArms`, `WeatherState`, `ChosenLine`) are numbered 200 to 202 since then, as upstream 0.1.12 took 80 to 82. Players with different builds cannot join each other (the existing version check refuses them); everyone needs
this build.

The log (`NVCoop.log`) has one line, with the tick (`GetTickCount`, ms), for each step: `click held`, `ChosenLine
sent`, `our line rendered`, `our speech started`, `held click re-issued` (or `held click dropped` with the reason),
`ChosenLine from ... received`, `...'s line started here` (with what was skipped) and `the answer in ...'s
conversation arrived`. Comparing both PCs' logs shows how well they are in step. `fakefriend ... talk
[talknpc=<ref id>]` plays the chooser's side every 15 s (a short and a long line, then the answer as a subtitle) and
logs its ticks; on the same PC as the game, the two logs give the timing exactly. Without more, the answer is a
made-up text with no voice; `talkline=<topic>,<info>,<response>,<text>` sends a real line of the game instead (form ids
as a host log shows them, e.g. Easy Pete's greeting `talkline=000000C8,00104C60,1,Howdy. What can Easy Pete do for
you?`), and the game says it with its voice. The chooser's side (the held click)
needs a real conversation in the game.

Test state: built 2026-11-30, not yet tested in game (unit tests for the message, the line cleaning and the rate
steps; `fakefriend talk` checked between two fakefriends on one PC).

## Holding the NPC a guest talks with

The host's game runs every NPC; a guest's NPCs are copies placed where the host's are. So when a guest talks with
someone the host's game has no conversation with (Easy Pete in the evening, for example), that NPC's schedule walks
it away on both PCs while the guest's dialogue is still open. Now the host holds that NPC while the guest talks: its
game restrains it (`SetRestrained 1`: it stays where it is and runs no AI routine) and lets it go again
(`SetRestrained 0`) when the conversation ends or moves on to someone else, the guest leaves, co-op stops, the NPC
dies, fights or is no longer loaded, after 5 minutes at the most, while the host has the pause menu or the sleep/wait
menu open (where it may save) or a loading screen shows, right before the host saves for everyone or makes a timed
autosave (and not again for 3 seconds), before a save loads and on the way to the main menu. Only one NPC is held at
a time, and only on the host. An NPC that is already restrained (by a quest, for example) is left as it is. An NPC
that stays restrained when it is let go, or is not restrained yet right after `SetRestrained 1` (the command may take
effect a little later; it is then not held in this conversation), is looked after: let go once it is (or becomes, within
2 seconds) restrained and loaded; up to 4 such NPCs, a newer one pushes out the oldest (log: "no longer looking after").
Log: "Dialogue: holding <name> (<ref>) while <guest> talks with them", "Dialogue: <name> (<ref>) let go (<reason>)".

| Setting (`Data\config\NVCoop.ini`, `[Settings]`) | Default | Meaning |
|---|---|---|
| `bHoldTalkPartner` | 1 | Read on the host; 0: the NPC a guest talks with follows its schedule as before |

The restrained state is part of the NPC in a save. Saves the game makes on its own while a guest talks (quicksave,
the game's autosaves) can't be seen coming and keep the NPC restrained (log: "the game saved ... is restrained by us"); so do NPCs that
co-op still looks after to let go (above).
Every such save is listed in `Data\config\NVCoop-held.txt` next to the player's `NVCoop.ini` (one line: the save's
name, the NPC's id within its plugin and the plugin's file name; at most 4 lines, the oldest goes; malformed lines
are dropped; save names are compared without case; the file is written to `NVCoop-held.txt.tmp` first and then
put in place). When a listed save loads, also after the game was restarted, the NPC is let go as soon as it is loaded
(looked at every 3 seconds until then or until the next load; log: "let go (held by co-op when the game saved ...)").
It is looked for only the first time it is loaded after that load, and for at most 10 minutes of play; later a quest
may restrain it for its own reasons, so it is then no longer looked for (log: "wasn't loaded within 10 minutes of
play"). A save whose name co-op doesn't learn can't be listed (warning: "the save's name isn't known").
A line goes when its save is saved again without a hold; the file is deleted when it is empty. A line
whose save was deleted stays until newer ones push it out (harmless). Test state: built 2026-11-30, not yet
tested in game (unit tests for the hold and let-go decisions and the file's lines; `fakefriend talk talknpc=<ref>`
sends such a conversation).

## NPCs that sit

A guest's NPCs are copies steered to where the host's are. A sitting NPC's place is inside its chair, so a copy that
did not sit as well (its own AI was in another state, or could not walk to the chair while co-op held its legs) was
steered into the chair and stood on top of it (seen with Easy Pete in Goodsprings). Now, when the host's NPC sits and
the guest's copy is within 200 units of it, co-op lets go of the copy's legs and asks it to sit in the furniture nearest
the host's NPC (within 128 units; the furniture is activated by the copy, as the game does it), up to 3 times, 2 seconds
apart; while the copy sits in that seat (within 64 units of the host's NPC) or sits down near it, it is left alone (no
steering, no turning). After each try its legs stay free for 1 second to start sitting down; if it does not, co-op holds
it standing where it was when first asked, until the next try and after the last one, instead of pushing it into the
seat or letting its own AI walk it away or into another chair. A copy that sits in another chair (more than 64 units from
the host's NPC) is moved out of it after a second, back to that standing place, and asked again while tries are left.
Further away it is walked over as before; when the host's NPC stands up, a copy that still sits is moved out of its seat
as before. No setting, no new message (the host already sent
"sits"). Log (debug): "NPCs: <ref> sits on the host; asked ours to sit in <furniture>", "... no furniture here is within
128 units of its place", and once "still doesn't sit after 3 tries ... held standing where it is". To check it alone: `fakefriend host ... npc=<ref>
npcsit=<x>,<y>,<z>[,<heading>]` shares that NPC standing 150 units beside the place for 20 s, then sitting there for
40 s, and again (log "Now NPC <ref> sits at its seat"); the game joins it with `Mode=auto` started after fakefriend.
Test state: built 2026-11-30 after a game for two (Easy Pete stood on his chair on the guest); unit tests for the
decisions; not yet tested in game.

## Weather

The original New Vegas Co-op syncs the game clock but not the weather, so each player's game picks its own (a weather
mod such as Desert Natural Weathers makes it obvious). Now guests follow the host's weather: the host's game reads its
sky about once a second and sends the weather at once when it changes, and again every 5 seconds; indoors it sends
nothing. A guest who is outdoors in the same worldspace as the host takes it with the game's `ForceWeather` (or
`SetWeather`, a fade, when the host's sky is fading from the weather the guest has), at most once every 2 seconds, as
an override, so the guest's region does not change it back. The override is released again (`ReleaseWeatherOverride`)
when co-op ends, before a save loads, on the way to the main menu, when the guest is in another worldspace than the
host, or when the setting is turned off. It is also released right before the guest saves its linked save ("Co-op -
<host> - ...", made whenever the host saves, also by the timed autosave), so that save keeps the region's weather; about
3 seconds later the host's weather is set again (the guest's sky changes back and forth once per save).

After a save loads, an override left in it is released (log: "released the override ... left in the loaded save") when
it is a weather this guest set as an override since the game was started, or when the save is a linked co-op save. An
override in any other save (a quest's scripted weather, for example) stays (log: "not ours; left as it is").

| Setting (`Data\config\NVCoop.ini`, `[Settings]`) | Default | Meaning |
|---|---|---|
| `bWeatherSync` | 1 | 0: the host does not send its weather and a guest does not follow it (an override already set is released) |

Known limit: the guest's own saves (quicksave, the game's autosaves, a save made in the menu) are not linked saves and
are written while the host's weather is still set; if the game keeps the override in the save (not verified), loading
it after the game was restarted keeps that weather until the console command `ReleaseWeatherOverride` gives the region
its weather back. Test state: built 2026-11-29, the release around saves and loads 2026-11-30; not yet tested in game.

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

## Catching up to the others' level

Players share XP while they play together, but someone who played alone, joined later or made a new character stays
behind. New Vegas Co-op gives a guest who joins the whole XP difference to the host at once, which can jump several
levels, and does nothing for a host who is behind. Now whoever is behind, the host or a guest, catches up to the highest
level among the players **one level at a time**: in a quiet moment co-op gives exactly the XP missing for the next level
(`RewardXPExact`), so each level up happens on its own, with its menu, its skill points and a perk every second level,
and a plugin that fills the level-up menu in (FNV-Domovoi) sees every level. The XP is that player's alone; it is not
shared with the others.

A quiet moment: the world has been loaded and running in co-op for 15 seconds, and for 3 seconds in a row no menu
(the level-up menu too), dialogue, V.A.T.S., sleep or wait, no scene holding the controls, the player neither dead, down
nor in combat, no friend down, and not at level 1 in Doc Mitchell's house (the character isn't finished yet). At least
8 seconds lie between two levels. The first one says "Co-op: catching up to <name>'s level <n>". It stops when the
levels are equal; XP within a level is left alone, except that a guest who joins at the host's level still gets the
host's XP as before. If the game doesn't raise the level within 30 seconds (its highest level), no more XP is
given at that level.

Every player's game tells its level when it changes and every 5 seconds while its world runs (message `PlayerLevel`,
203; the host passes it on; the protocol stays 88, because other builds are refused by the plugin check anyway). After a
load only levels told since then count, so a host who went back to an older save is not pulled up to a level told before
it. A guest without the matching linked save keeps its character, though, and tells its level again: the host then
catches up to that.

| Setting (`Data\config\NVCoop.ini`, `[Settings]`) | Default | Meaning |
|---|---|---|
| `bLevelCatchUp` | 1 | Each player's own choice, read again while playing; 0: this player gets no levels this way, and a guest who joins gets the whole XP difference to the host at once, as in New Vegas Co-op |

Log: "Level: <xp> XP more for level <n> ...", "Level: caught up, level <n>". To check it alone: `fakefriend ... level=<n>`
tells that level. Test state: tested in the emulator as the host with
`fakefriend level=4` (levels 1 to 4 one by one, each with its own level-up menu, filled in by FNV-Domovoi), with a
menu open (nothing given) and with `bLevelCatchUp=0` (nothing given); not yet tested by two players or as a guest.

## Catching up with a faster player

A player's copy on the other machines runs at up to 135 % speed in the original co-op mod when it falls behind. FNVVR
lets a VR player sprint at 1.45 times the run speed (`d3d9.vrSprint`, default speed `d3d9.vrSprintSpeed = 1.45`), so
the upper limit is now 180 % (150 % until 2026-12-26; FNVVR sprints at 175 % by default since then): the copy of a sprinting player keeps up instead of falling further behind for the whole
sprint. The lower limit (75 %) and the steps are unchanged. Test state: built 2026-12-22, not yet tested in game.

## Enemies on one PC only (guest set right to the host's)

In a game for two (2026-12-25) enemies were sometimes on one PC only: on the guest the friend seemed to shoot into
the air, and the guest's log said "Desync: NPC ...: not here" for up to 98 s (a Bighorner Bull after loading a save, a
Prospector after following the host to another place and waiting, a Bark Scorpion). The cause: a guest's NPCs are its
own references of the same NPCs, steered to the host's. When the guest's game has such a reference in a place that is
not loaded for the guest (each game moved the wandering creature elsewhere, or the guest's save has it elsewhere), the
game has nothing to steer, and New Vegas Co-op waited until the guest's game loaded it on its own. The host wins now:

- **A copy when ours is missing:** a living NPC the host shares within `ResyncRange` of the guest (and within the
  guest's loaded area) whose reference has not been in the guest's game for 2 seconds gets a copy made, as New Vegas
  Co-op does for NPCs the host's game made while playing: same base or levelled roll, the host's place, health,
  gear and attacks; the guest's hits on it count for the host's NPC. When the guest's own reference turns up later, it
  takes over and the copy is deleted (or, rolled differently, the own one is switched off as before). Copies are not
  kept in saves (as all copies). Log: "NPCs: the host's <ref> ... isn't in our game ...; making a copy of it",
  "... is in our game again; it takes over from the copy we made".
- **Enemies the host's game doesn't have are switched off on the guest:** New Vegas Co-op holds the guest's own
  actors still that the host does not share (they go through and do not fight). Now one of them that would attack the
  guest is switched off ("disabled": gone, no AI, no attacks) when it is within `ResyncRange` of the guest, inside the
  area the host's game runs (within the loaded cells around the host's player, the host in the same place for at
  least 3 seconds), the host's NPC list with NPCs of this place arrived within the last 2 seconds and is not full,
  and all this has held for 3 seconds in a row without the host sharing it (the time counts from when the conditions
  hold, not from when the guest started holding it, so when the host arrives its game first gets 3 seconds to share
  what it loaded): there the host's game does not have it (dead or gone). Never named or quest actors (persistent references) or the guest's
  companions. When the guest runs ahead into cells the host has not loaded, the guest's own enemies stay real and
  keep attacking as before (maintainer's decision 2026-12-26). A switched-off enemy comes back when the host shares
  it, when it is outside the host's area again (more than 500 units), more than `ResyncRange` + 1000 units from the
  guest, when the host's NPC list has not come for 10 seconds, when the guest goes elsewhere (a loading screen or
  another place), right before the guest's linked saves, at every save (no hiding for 10 s after it), and when
  co-op ends. The guest's other saves (from the menu, quicksaves, the game's autosaves at doors, travel and waiting)
  come without warning: xNVSE tells plugins about a save only after the game has written its data (emulator, run
  c119: switched on at that message, the enemy was still switched off when the save was loaded alone). So the ones
  switched off then are listed for that save in `NVCoop-hidden.txt` next to the player's `NVCoop.ini` (save name, ref
  id within its plugin, plugin file name, `*` for refs the game made while playing; at most 128 lines, the format of
  `NVCoop-held.txt`), and when that save loads, in any role, each is switched on as soon as it is loaded, during
  the first 10 minutes. Saving it again lists it anew. Without this a guest's save loaded alone would keep them
  switched off for good: the host never shares those actors, so no host's game switches them on. Log: "Saves:
  \"<save>\" was written while <n> of our enemies were switched off ...", "NPCs: \"<save>\" keeps <n> of our
  enemies switched off ...; each is switched on when it is loaded". Switching off and back: "NPCs: <name> (<ref>),
  our enemy ... isn't in the host's game there ...; switched off here", "... is back (<why>)".
  One that is to come back while its cell is not loaded (the guest went elsewhere) stays on the list (at most 64) and
  is switched on as soon as it is loaded again; log "... is to come back (<why>) but isn't loaded; switched on when it
  is loaded again". That list in memory goes only when another save loads (then the save's own list applies).
- For this the host now also sends the base of placed NPCs in the field that was sent as 0 (no protocol change; both
  players need this build anyway).

| Setting (`NVCoop.ini`, `[Coop]`) | Default | Meaning |
|---|---|---|
| `ResyncRange` | 6000 | Within this many game units of the guest (about 85 m; at most the guest's loaded area) the guest is set right to the host's; 0 = off |
| `HealthMatchSeconds` | 3 | A guest's copy whose health is off the host's NPC's (by more than a quarter of its max health, at least 10) this many seconds, while the host's does not change, is set to the host's; 0 = off |
| `ExplosionHits` | 1 | 0: the guest's explosion damage on copies that the game's hit event missed is not sent to the host |

**Health of copies and the guest's grenades** (the same game: "Desync: NPC ...: health 11 here, 95 in the host's
game" for two Recruit Legionaries while the guest fired a grenade rifle; the copies died on the guest and were brought
back again and again, the host's stayed at 95). Cause, from the guest's log: a guest's hits reach the host through the
game's hit event (xNVSE `OnHit`, attacker = the player), which notes the target's health and sends what it lost by the
next frame. For the guest's grenade explosions the event was missing (no hit logged for 6 explosions near them) or came
after the damage (logged "hit for 2.1", "for 0.0"), and a copy the blast killed is skipped (health 0). So the host
never heard of the damage; and the guest set a copy's health to the host's only when the host's changed, so the
guest's copy kept its lower health until it died there. Now:

- **The guest's explosion damage is sent:** for 1.5 seconds after one of the guest's own explosions, the health a copy
  within 1000 units of it loses (also when it dies) is added up for half a second, the damage the hit event reported
  for it in that time is taken off, and the rest (at least 1 point) is sent to the host as the guest's hit, as any
  other; when the copy died of it (a loss near the explosion took it from alive to dead, not a death of another
  cause in that time), the hit says so, so that upstream 0.1.12's friend kills let the host's NPC die
  too. Log (debug): "NPCs: our explosion took <n> health from our copy of <ref> that the hit event didn't report;
  sending it to the host"; every 30 s a count.
- **Host wins on health:** a copy whose health stays off the host's NPC's for `HealthMatchSeconds` is set to the
  host's (not while explosion damage is still being added up). Log (debug): "... had health <n>, the host's <n> ...;
  set to the host's".

Test state: built 2026-12-26 after the game for two; unit tests for the decisions; emulator (game as guest of
fakefriend): a missing far NPC was copied after 2 s, a placed hostile gecko was switched off after 3 s and back when
co-op ended, an unaggressive rat was left alone; saved from the console while the gecko was switched off, the save
loaded alone had it switched off without the list and switched on with it (run c119 s2/s3). Explosion damage and the health match need a real game for two. To check a missing copy alone:
`fakefriend host ... npc=<ref> npcbase=<base>` shares that NPC (with its base, as a real host sends it) 300 units
from the player; a non-persistent ref from far away is not loaded on the guest, which then makes a copy.

## A dump when the game stops

New Vegas Co-op logs where the game thread is when the game has stopped for 8 seconds (`Freeze:` and `Freeze stack:`
lines). When it is still stopped after a minute, this build also writes one dump of all threads per game start,
`NVCoop-freeze-<date>-<time>.dmp` in the game folder (log "Freeze dump written: ..."), as for a crash, also after the
`Freeze stack:` reports have stopped (New Vegas Co-op reports at most five stops per game start). The stack scan
alone could not tell what the game thread waited for when a guest stopped right after following the host into Primm
(game for two 2026-12-25: the game thread waited in Havok code, the physics engine, at Windows' Sleep). Test state:
built 2026-12-26, not tested (needs a game that stops).

## Fixes taken from Mojave Together (experimental branch)

Branch `exp/mojave-together-fixes` only, which is also on upstream 0.1.13 (protocol 88, see "Chosen dialogue lines
read aloud"). Ideas from Alatvian's Mojave Together 5.x (a modified New Vegas Co-op), written again for this code
base from its changelog and, for the later ones, checked in its DLL; analysis and what was left out:
[mojave-together-analysis.md](mojave-together-analysis.md). None of them changes the protocol.

- **No self-wait after arriving:** a friend whose arrival the host's world waited for no longer slows its own world
  until the host's answer comes back (the fade-in after a load door stalled: black screen, no sound).
- **No load wait or follow during a door trip or a fade:** for 1.5 s after a world load or a change of place, and from
  the first frame of the player's door fade until 1.5 s after its end (a fade counts for at most 5 s), the world isn't
  slowed for a load wait and the player isn't moved to follow the group. A player who takes a door while the world
  waits goes through at normal speed; the wait goes on 1.5 s after the arrival. Log: "Settling: the player's fade has
  lasted over 5 s ..." when a fade never seems to end. (The first version slowed the world again between the fade out
  and the change of place, and the game hung for good.)
- **No load wait while a menu is open:** while the player has a menu open (dialogue, barter, a message box ...) and for
  1.5 s after it closes, the world isn't slowed for a load wait. Menus fade in and out with the game's time: in the
  slowed world a message box stayed invisible over a blurred picture until the wait ended (up to 60 s; headset session
  h31, run c129), and a closed one didn't go away. The price: the world around that player runs on meanwhile, as it
  does in menus in co-op anyway.
- **No follow to where we are:** a friend who took the same door as the leader isn't moved there again when the
  follow countdown ends. Log: "Already at <name>'s place <space>; not following".
- **Load doors with scripts aren't shared as uses:** using a scripted door that leads elsewhere (the Strip's gates)
  no longer plays the door back in the other games (it took that player through the door too). Their quest
  commands still go to the host.
- **A played-back use isn't our door trip:** while a friend's use of a door or activator is played back in our game
  (as our player), it is no longer noted as a door our player took (upstream 0.1.12's split zones would otherwise
  treat it as our own trip).
- **Weapon copies without scripts:** the weapons other players' characters and copies of NPCs hold no longer run the
  original weapon's item script.
- **Named NPCs keep their own roll:** a placed NPC with its own name, factions, packages or script whose look comes
  from a levelled list (the Gomorrah cashier) isn't replaced by a copy of the host's roll any more (the copy lost its
  name and dialogue). Creatures and anonymous spawners still are. Log: "... rolled differently in the host's game,
  but its name, factions, packages or script are its own: ours stays".
- **NPC states in smaller messages:** the host sends NPC states in messages of at most 20 NPCs (under 1,200 bytes),
  so Steam keeps them unreliable and a lost one no longer holds up the others.
- **No bleeding out during a load wait:** a downed player's bleed-out pauses while the host's world waits for
  someone's load; the "You're down! N s until you bleed out" countdown on the downed player's screen waits too.
- **A quick reconnect replaces the old connection:** a player who joins again (same name, same address or Steam
  account) while the host still has the old connection open (the game crashed, or left and came back within the
  network timeout) no longer shows up twice: the host closes the old connection ("Replaced by your new connection")
  before welcoming the new one (checked in Mojave Together's DLL). Log: "<name> reconnected before the old connection <n> closed; replacing it". Two
  players with the same name on the same PC or behind the same address would replace each other; give them different
  names.
- **Explosion lists locked:** the lists of harmless and quiet explosion copies (made to show others' explosions) are
  guarded by a lock, as the game's explosion start, which co-op watches, may run on another thread while the main
  thread adds to them. Nothing changes in play.
- **Far cells: no read of a deleted cell:** letting go of a far cell outside the worldspace the host is in deletes
  it; the log line after that read the deleted cell's state. It now logs the state from before ("let go (was state
  <n>)").
- **Far cells: the lamps indoors stay on:** while the host is in an interior and a friend is elsewhere, the host's
  game attaches the cells around that friend ("Far cells", "Far interiors"). The game's attach function also makes
  the new cell's portal graph the world's, which dropped every lamp of the interior the host was in, until it was
  entered again: the room went dark, and a dialogue in it, which has a light of its own with some weather mods,
  looked much brighter than the room. Cells attached for friends now leave the portal graph alone. Tested in the emulator (host in
  the Goodsprings store, friend outside).
- **Borderless window, partial take-over undone:** when co-op can take over only part of the game's INI reading
  for the borderless window (another mod hooked the rest; log "Display: couldn't take over the game's INI
  reading"), the parts it did take over are now put back, so full screen really is left as the game has it (before,
  they stayed and the game always started windowed).

Test state: written 2026-12-28 without a build (that session could neither build nor run the tests); unit tests
added for the decisions (arriving friend, shared door uses, levelled rolls, message size, bleed-out pause, quick
reconnect). Needs the build, `nvcoop_tests` and a game for two.
