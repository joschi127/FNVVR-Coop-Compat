# Mojave Together 5.2.5: what this fork takes

Analysis of Alatvian's **Mojave Together** (V5.2.5, a modified New Vegas Co-op based on upstream 0.1.13) against
FNVVR-Coop-Compat (`vr-compat`, upstream 0.1.11 + fnvvr.18), done 2026-12-28 on the experimental branch
`exp/mojave-together-fixes`.

- **Source:** only Mojave Together's `CHANGELOG.md`, `README.md`, MCM file and the compiled `NVCoop.dll`; its source
  code wasn't available. Every fix taken was written again for this code base from the changelog's description, with
  a `FNVVR-Coop-Compat:` comment and "Idea from Mojave Together <version> (Alatvian)" at the change. Both mods are
  under the New Vegas Co-op licence.
- **DLL not checked:** the session that did this couldn't run tools on files outside the repository, so no constant,
  offset or condition was checked against the DLL. Only fixes that need no such value, or whose values come from
  this repository or xNVSE's headers, were taken. Everything else is listed as open.
- **Base differs:** Mojave Together builds on 0.1.13 (with 0.1.12's "go your own way" doors, far interiors, LAN lobby
  and so on); this fork is on 0.1.11. Many of its fixes are for code this fork doesn't have.
- **Protocol:** unchanged (79). Nothing taken needs every player on the new build.
- **Not built, not tested:** no Windows build, no cmake and no Wine in that session; `nvcoop_tests` needs the MSVC
  build (or MinGW + Wine). Unit tests were added for the decisions but haven't run yet.

## Taken (one commit each)

| Mojave Together | Fix | Commit |
| --- | --- | --- |
| 5.0.4 | An arriving friend no longer waits for itself (`Coop::SendArrived` clears a freeze that names us) | `Loading: an arriving friend no longer waits for itself` |
| 5.0.3 / 5.0.4 | No load wait (`SetWorldSpeed`) and no group follow while the game fades in: 1.5 s after a world load or a change of place, and while the player's fade state (`HighProcess` 0x3E8, already used here) isn't 0, at most 5 s (`Settling`, `game::PlayerFading`) | `Loading and follow: wait while the game fades in after a load or a door` |
| 5.0.3 | No follow to the place we're already at (took the same door) | `Follow: don't follow a friend to the place we're already at` |
| 5.2.1 | Scripted doors that lead elsewhere (ExtraTeleport with a linked door; the Strip's gates) aren't sent or played back as `ActivatorUse`; their quest commands go to the host | `Activations: don't share uses of scripted doors that lead elsewhere` |
| 5.0.2 (part) | Harmless weapon copies carry no item script (`TESObjectWEAP::scritpable.script = nullptr`) | `Weapons: harmless copies carry no item script` |
| 5.1.1 | A placed NPC with its own name, factions, packages or script keeps its own levelled roll; creatures and anonymous spawners (template flags 0x02A4, no own name) still swap (`coop::ShouldSwapRerolled`, `game::KeepOwnRoll`). Flag values from xNVSE's `TESActorBaseData` | `NPCs: a named placed NPC keeps its own levelled roll in a guest's game` |
| 5.0.0 (Wave 1B, part) | NPC states in messages of at most 20 NPCs (under 1,200 bytes; Steam sent bigger ones reliably) | `NPCs: send NPC states in messages of at most 20` |
| 5.0.0 (Wave 1B, part) | No bleeding out while the host's world waits for a load (`CheckDowned`) | `Downed: no bleeding out while the world waits for someone's load` |

## Not applicable here (checked)

| Mojave Together | Why not |
| --- | --- |
| 5.0.1 Steam P2P close grace | This fork's `SteamSession` never calls `CloseP2PSessionWithUser`, so nothing cuts off `ModsMatch`/`kBye`; ENet uses `enet_peer_disconnect_later`. |
| 5.2.3 `g_keepIndoors = false` | 0.1.11's far cells have no "keep indoors"; `UpdateFarArea` lets go of all of them when the host isn't outdoors. |
| 5.0.0 far cells `LetGo` use-after-free | `LetGo` logs before `erase`, and `std::map::erase(key)` with a key from the erased node is safe in MSVC's library; the `kTesAttachedList` "push order" fix isn't described well enough to compare. |
| 5.2.2 MCM duplicate key `"26"`, 36-option limit | `data/MCM/NVCoop.json` has no duplicate keys (checked with a JSON parser); the extra options are Mojave Together's own. |
| 4.0.2 `Objects` log churn | The lines in question are `LOG_DEBUG` here. |
| 5.0.0 `popups` `kQuestions` for the LAN lobby, `kMaxStandInBases` | LAN lobby isn't in this fork; stand-in bases (32) not seen as a problem here. |
| 0.1.12 / 0.1.13 entries | Upstream's (Zyrcxies) releases; they come with the upstream merges, not from here. |

## Left out (features, balance, behaviour changes)

Not bug fixes, or changes of how the game plays that are the maintainer's to plan (guidelines: plan behaviour
changes first): 2.0.0 to 5.2.5 features (party HUD, weather and radio sync, trade browser and `/give`, LAN discovery,
chat commands, recent hosts, checkpoints, rotating saves, casino comps per player, map marker sync, activity badges,
pose rate 40 Hz and smoother tuning, mod manifests, xNVSE query commands, password and ban list, Trade v2,
protocol 88 to 92 messages), `FarCells` off by default (5.2.3), occlusion INI handling and `/fixrooms` (1.0.0,
5.2.4), vendor stock protection and `/restock` (5.2.5), puppet ammo cap 20 (1.0.0), sight-based threat seeding
(1.0.0), `kFarAreaRadiusIndoors` (1.0.0, 0.1.12 code).

## Open (worth doing, not safe without more checking)

| Mojave Together | What's missing |
| --- | --- |
| 5.2.2 Actors `Disable` instead of `MarkForDelete` in `game::Remove` (`AttachFinish` CTD at `0x0054C7C0`) | Not checked in the DLL or the game. Clashes with this fork's removal of co-op characters left in saves (`RemoveLeftoverCharacters`): only disabling them would let them pile up in saves. Needs a crash to reproduce and a plan for leftovers. |
| 5.0.2 `ScopedSuppressItemScript` (YUP `RechargerWeaponMFCellAddSCRIPT` `OnAdd` CTD on corpse sync) | Clearing an item's script pointer while adding it may leave the item without its `ExtraScript` for good (scripted items would stop working after looting). Needs the DLL's exact scope and a test with YUP. |
| 1.0.0 Quick-reconnect duplicate players | Needs the reconnect path (`Hello` with the same name and origin before ENet times out) checked; would change join handling. |
| 5.0.0 Wave 1A thread-safety items (`g_explosionsLock`, `Speech`/`VoiceOut` destructor joins, atomic `Log::g_console`, `LdrLoadDllHook` logging under the loader lock, IAT rollback, `SafeOpenMenus`) | Each needs comparing with 0.1.11's code; several files differ from 0.1.13. Good candidates for a next pass. |
| 5.0.0 session reset hygiene (`ResetSessionCaches` and others) | Needs a list of this fork's per-session state first. |
| 5.0.0 `Both::Poll` drain starvation, reliable packets under buffer pressure, 3 transport channels | Transport changes; channels would change the wire. |
| 5.0.0 `TalkLock::MayTalk` NPC lock check, `StopFightsWithNoTarget` re-fetch, `WriteReputation` clamp, negative `g_healFix` clamp | Too briefly described to compare without the DLL. |
| 4.0.2 Steam pump 8 ms drain cap; 3.0.0/4.0.2 stand-in frame slicing | Performance tuning; needs measuring in a game. |
| 5.0.3 `2000 ms` door trip grace (`g_doorTripGraceUntil`) | Taken as the 1.5 s `Settling` grace after a change of place; the exact 2 s window and `TakeDoorTrip` are 0.1.12 code. |

## Next steps

1. Build (`x86` / `release`), run `nvcoop_tests`.
2. Game for two: load door with follow (fade-in, no black screen), the Strip's gate, Gomorrah's cashier as guest, a big
   fight over Steam (NPC sync), downed player during a load.
3. Check the open entries against the DLL (`objdump`, strings) in a session that may read it.
