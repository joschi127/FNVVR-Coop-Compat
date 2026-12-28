# Mojave Together 5.2.5: what this fork takes

Analysis of Alatvian's **Mojave Together** (V5.2.5, a modified New Vegas Co-op based on upstream 0.1.13) against
FNVVR-Coop-Compat on the experimental branch `exp/mojave-together-fixes`. First pass 2026-12-28 on upstream 0.1.11
without the DLL; second pass the same day after merging upstream 0.1.12 and 0.1.13, with the DLL.

- **Source:** Mojave Together's `CHANGELOG.md`, `README.md`, MCM file and compiled `NVCoop.dll` (in the git-ignored
  `local/mojave-together-5.2.5/`); its source code isn't available. Every fix taken was written again for this code
  base, with a `FNVVR-Coop-Compat:` comment and "Idea from Mojave Together <version> (Alatvian)" at the change. Both
  mods are under the New Vegas Co-op licence.
- **DLL checked (second pass):** strings with their addresses and the code that uses them (`objdump -d`, a small
  Python PE reader for string references and jump tables). Where a fix below says "checked in its DLL", the condition,
  scope or order was read from its machine code, not only from the changelog.
- **Base:** this branch is now on upstream **0.1.13** (merges of 0.1.12 and 0.1.13, see below), the same base as
  Mojave Together. Fixes it made to 0.1.12/0.1.13 code (split zones, far cells, parked actors) now apply here too.
- **Protocol:** 88 (upstream 0.1.12/0.1.13: 87, plus one for the fork's own messages as before; they moved to
  message types 200 to 202). Nothing taken from Mojave Together needs a protocol change.
- **Not built, not tested:** this machine has no MSVC, cmake or Wine, and compilers may not be run in these sessions;
  `nvcoop_tests` hasn't run. The merges and every commit were checked by reading (two independent reviews of the
  merges); unit tests were added where a decision can be tested.

## Upstream 0.1.12 and 0.1.13

Merged as two merge commits (`Merge New Vegas Co-op 0.1.12 ...`, `... 0.1.13 ...`), as the guidelines ask (one
upstream commit per version, merged). Conflicts and how they were resolved:

| Where | Resolution |
| --- | --- |
| Message types | Upstream 0.1.12 took 80 to 84 (`NpcSpotAsk`, `NpcSpots`, `Greet`, `Ping`, `SplitZones`), the numbers of the fork's `PlayerArms`, `WeatherState`, `ChosenLine`; those are 200 to 202 now. Protocol 88. |
| NPC states | Upstream sends one message per place (fair split of 64 NPCs); each is still cut into parts of at most 20 (`kNpcsPerUnreliableMessage`). |
| Open loot screens | Upstream's close-and-match replaces the fork's "not changed while open" guard (same crash). |
| Say call | Upstream's corrected third parameter with the fork's subtitle handling. |
| Leftover characters in a save | The fork still removes them on the first frame after the load; upstream 0.1.13's `StopFightsWithNoOne` runs at the load and again right before the removal. |
| Levelled rolls | Upstream's `CopyRecipe MakeCopyFrom` next to the fork's `ShouldSwapRerolled`; upstream builds no levelled copies yet (`kBuildLevelledCopies = false`), so `KeepOwnRoll` is still needed. |

Found in the reviews of the merged result and fixed in their own commits: a missing NPC's copy forgotten while its
loot screen is open (`m_missing`), the guest's explosion kills without upstream's new `killed` flag.

Mojave Together fixes already on this branch that upstream 0.1.12/0.1.13 now also has: none. Mojave Together's
changelog lists 0.1.12 and 0.1.13 as upstream's entries; they come with the merges. Checked against upstream's code:
the arriving friend, `Settling`, the follow check, scripted load doors, weapon copies without scripts, named NPCs'
rolls, 20 NPCs per message and the bleed-out pause don't overlap with it (upstream sends levelled lists as the base of
placed NPCs now, which makes the fork's `PlacedBase` partly redundant; it stays for NPCs that aren't levelled).

## Taken (one commit each)

| Mojave Together | Fix | Commit |
| --- | --- | --- |
| 5.0.4 | An arriving friend no longer waits for itself (`Coop::SendArrived` clears a freeze that names us) | `Loading: an arriving friend no longer waits for itself` |
| 5.0.3 / 5.0.4 | No load wait (`SetWorldSpeed`) and no group follow while the game fades in: 1.5 s after a world load or a change of place, and while the player's fade state (`HighProcess` 0x3E8) isn't 0, at most 5 s (`Settling`, `game::PlayerFading`); since the hang below also for 1.5 s after the fade's end (`coop/settle.h`) | `Loading and follow: wait while the game fades in after a load or a door`, `Loading: don't slow the world in the middle of a door trip` |
| 5.0.3 | No follow to the place we're already at (took the same door) | `Follow: don't follow a friend to the place we're already at` |
| 5.2.1 | Scripted doors that lead elsewhere (ExtraTeleport with a linked door; the Strip's gates) aren't sent or played back as `ActivatorUse`; their quest commands go to the host | `Activations: don't share uses of scripted doors that lead elsewhere` |
| 5.0.2 (part) | Harmless weapon copies carry no item script | `Weapons: harmless copies carry no item script` |
| 5.1.1 | A placed NPC with its own name, factions, packages or script keeps its own levelled roll (`coop::ShouldSwapRerolled`, `game::KeepOwnRoll`) | `NPCs: a named placed NPC keeps its own levelled roll in a guest's game` |
| 5.0.0 (Wave 1B, part) | NPC states in messages of at most 20 NPCs | `NPCs: send NPC states in messages of at most 20` |
| 5.0.0 (Wave 1B, part) | No bleeding out while the host's world waits for a load (`CheckDowned`) | `Downed: no bleeding out while the world waits for someone's load` |
| 1.0.0 | A quick reconnect replaces the old connection: same name and same origin (address or Steam name), the old one is kicked ("Replaced by your new connection") before the new one is welcomed (`coop::IsReconnectOf`, `Coop::WelcomePlayer`). Checked in its DLL. Unit and loopback test. | `Join: a quick reconnect replaces the old connection` |
| 5.0.0 (Wave 1A) | The harmless/quiet explosion lists are locked: the explosion hook may run on another thread and read them while the main thread adds | `Explosions: lock the lists of harmless explosion copies` |
| 5.0.0 (Wave 1A) | A partial take-over of the INI reading (borderless window) is undone by the exact import slots; the old rollback found none and left the hooks in | `Display: undo a partial take-over of the INI reading exactly` |
| 5.2.1 | A played-back use isn't noted as our door trip (`g_holdPlayerEffects` before `NoteDoorUse`; 0.1.12 code). Checked in its DLL. | `Split zones: a played-back use isn't noted as our door trip` |
| 5.0.0 (Wave 1A) | Far cells' `LetGo` no longer reads a cell it deleted (0.1.12 code). Checked in its DLL ("was state"). | `Far cells: don't read a cell after deleting it` |

## The hang at a load door during a load wait (fixed)

Seen in the emulator tests with the game as guest: a load door used while the world waits hung the game for good
(`FalloutNV.exe+8F8C69` and nearby). The build before `Loading and follow: wait while the game fades in ...` went
through, the build with it hung.

- The player's fade state is only set for a moment before the game moves the player: `Settling` ended the slow motion
  ("the world goes on") and allowed it again one frame later ("the world waits"), before the change of place.
- Moving the player through the door steps the physics once more (`bhkWorld`, `0x00C6AFE0`). It runs up to the stored
  length of the frame (`0x011AFE64`, still 16 ms at normal speed), in steps of a fixed length times the current time
  multiplier (`0x011AC3A0`, now 0.0001: 0.0000016 s). From 32 s of physics time on, a step that small no longer
  changes the 32-bit float clock, so the loop never ends.
- Now `coop::Settle` also holds the slow motion off for 1.5 s after the fade's end, which covers the change of place;
  from there the change of place's own 1.5 s and the fade in take over.
- Rule for later changes: never lower the world's speed in a frame in which the game may still move the player.
  Moves without a door fade (a script's `MoveTo`, `coc`) in exactly the frame a wait starts are not covered; not seen.

## DLL findings on the open entries

| Mojave Together | What the DLL shows | Decision |
| --- | --- | --- |
| 5.0.2 `ScopedSuppressItemScript` | A small RAII object (constructor at `0x1005A8E0`): for armour and clothing (`TESScriptableForm` at +0x3C, script +0x40), lights (+0x7C), weapons and weapon mods (+0x6C), ammo (+0xA0) and aid items (+0x8C) it saves the base form's script pointer and sets it to null; the destructor puts it back. Used at five calls: the scripts "add and equip", "add items", "wear at condition" (twice) and "change item kind", and only when the target isn't the player. So the item's base script is gone only during that one script call. | **Left out.** An item added while its base has no script gets no script instance (`ExtraScript`) of its own, so a scripted item put into a body or box this way may stay without its script when a player loots it later; that can't be checked without the game. If wanted, a safe part is gear put on other players' characters (stand-ins), which nobody loots. |
| 5.2.2 `Disable` instead of `MarkForDelete` | `game::Remove` (`0x1006B660`): a reference that isn't made while playing (not `FF`) is only disabled; an `FF` actor (`Character` 0x3B, `Creature` 0x3C) is only disabled; other `FF` references get "Disable + MarkForDelete". Its leftover removal logs "Removed ... (disabled safely; ...)": leftovers are only disabled, never deleted. | **Left open.** Upstream 0.1.12 now parks copies (disabled, reused) and deletes them at the next load; the fork removes leftovers after the load. Disabling only would make them pile up in saves; needs the crash (Strip, `AttachFinish` `0x0054C7C0`) reproduced and the maintainer's choice. |
| 1.0.0 quick reconnect | See "Taken". Match: same name and same origin string (both non-empty, or both empty in Mojave Together; this fork wants both non-empty). | Taken. |
| 5.0.0 Wave 1A | Explosion lists, IAT rollback and `LetGo` taken (above). `InterlockedExchange` on the explosion slot: an aligned 4-byte store is already atomic on x86. `SafeOpenMenus`: upstream's `ReadMenuStack` is already inside `__try`. `Speech`/`VoiceOut` joining their threads in the destructor: only run at process exit, when Windows has already ended the threads; joining under the loader lock could hang if a plugin were unloaded, so the detach stays. `Log::g_console`: only set by the tools at start. `LOG_INFO` inside the `LdrLoadDll` hook: the logger takes only its own short lock, low risk. | Rest not taken. |
| 5.0.0 negative `g_healFix` clamp, `WriteReputation` | Already safe here: `ApplyHeals` clamps the fix so health stays at least 1; reputations come through `Reader::F32`, which rejects non-finite values. | Not needed. |
| 5.2.3 `g_keepIndoors = false` | 0.1.12's far cells keep exterior cells while the host is indoors (`g_keepIndoors = true`), so friends outside keep their area. Mojave Together turned that off (and far cells off by default) for a crash at `FalloutNV.exe+25893A` on the host's way out. | **Left open:** turning it off undoes part of 0.1.12's "go your own way" (a friend outside while the host is in a building); the maintainer's choice, best after seeing the crash. |

## Not applicable here (checked)

| Mojave Together | Why not |
| --- | --- |
| 5.0.1 Steam P2P close grace | This fork's `SteamSession` never calls `CloseP2PSessionWithUser`, so nothing cuts off `ModsMatch`/`kBye`; ENet uses `enet_peer_disconnect_later`. |
| 5.2.2 MCM duplicate key `"26"`, 36-option limit | `data/MCM/NVCoop.json` has no duplicate keys; the extra options are Mojave Together's own. |
| 4.0.2 `Objects` log churn | The lines in question are `LOG_DEBUG` here. |
| 5.0.0 `popups` `kQuestions` for the LAN lobby, `kMaxStandInBases` | LAN lobby isn't in this fork; stand-in bases (32) not seen as a problem here. |
| 0.1.12 / 0.1.13 entries | Upstream's (Zyrcxies) releases; merged. |

## Left out (features, balance, behaviour changes)

Not bug fixes, or changes of how the game plays that are the maintainer's to plan (guidelines: plan behaviour
changes first): 2.0.0 to 5.2.5 features (party HUD, weather and radio sync, trade browser and `/give`, LAN discovery,
chat commands, recent hosts, checkpoints, rotating saves, casino comps per player, map marker sync, activity badges,
pose rate 40 Hz and smoother tuning, mod manifests, xNVSE query commands, password and ban list, Trade v2,
protocol 88 to 92 messages), `FarCells` off by default (5.2.3), occlusion INI handling and `/fixrooms` (1.0.0,
5.2.4), vendor stock protection and `/restock` (5.2.5), puppet ammo cap 20 (1.0.0), sight-based threat seeding
(1.0.0), `kFarAreaRadiusIndoors` 2 to 1 (1.0.0, performance tuning), `MarkForDelete` of dead parked actors (5.0.0,
contradicted by its own 5.2.2).

## Open (worth doing, not safe without more checking)

| Mojave Together | What's missing |
| --- | --- |
| 5.2.2 actors only disabled | See the DLL findings: a plan for leftovers and the crash to reproduce. |
| 5.0.2 `ScopedSuppressItemScript` | See the DLL findings: whether looted items get their script instance back (a test with YUP's MF cell recharger), or only the stand-in part. |
| 5.2.3 far cells while the host is indoors | See the DLL findings. |
| 5.0.0 session reset hygiene (`ResetSessionCaches` and others) | Needs a list of this fork's per-session state first. |
| 5.0.0 `Both::Poll` drain starvation, reliable packets under buffer pressure, 3 transport channels | Transport changes; channels would change the wire. |
| 5.0.0 `TalkLock::MayTalk` NPC lock check, `StopFightsWithNoTarget` re-fetch, `ShowOnMap`/`PlayerIdOf` liveness, `SendItems` split-zone guard | Too briefly described to compare; not found as strings in the DLL. |
| 4.0.2 Steam pump 8 ms drain cap; 3.0.0/4.0.2 stand-in frame slicing | Performance tuning; needs measuring in a game. |

Seen in the merge reviews, not Mojave Together's and not fixed (maintainer's choice): with players going their own
way, the fork's stray-enemy switch-off only acts near the host; weather sync keeps the host's last outdoor weather
for a guest outdoors while the host is indoors; upstream's pings are flat HUD marks without a place in the world
for VR.

## Next steps

1. Build (`x86` / `release`), run `nvcoop_tests` (with the merges, 290+ tests).
2. Game for two on 0.1.13+fnvvr.19: going separate ways (doors, far interiors), looting with the screen open, load
   door with follow (fade-in), the Strip's gate, Gomorrah's cashier as guest, a big fight over Steam, a downed player
   during a load, a guest's quick reconnect, game over and loading the last save.
3. Decide the open entries (leftover actors, item scripts, far cells indoors).
