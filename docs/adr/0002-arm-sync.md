# 0002: Arm sync: a VR player's arms and head on their character

- Status: Accepted (prototype, build `0.1.11+fnvvr.11`, reworked up to `0.1.11+fnvvr.13`; headset sessions h17 and h17b
  passed with the fake friend, a test with two players is pending)
- Date: 2026-11-28
- Decided by: the maintainer

## Context

New Vegas Co-op shows each other player as a character that plays the game's animations: walking, running,
sneaking, the weapon drawn, aiming up and down (pitch). A player in VR (FNVVR) points, waves, aims sideways and looks
around with their head, and none of it shows: their character keeps its animation.

Options considered:

1. **Whole body**: send every bone of the character. In VR there is no body pose to send (FNVVR knows the head and
   two hands only), the walking animations New Vegas Co-op already sends would have to be replaced, and bones from
   the network fight the character's own movement (sliding feet). A large change with a likely worse look.
2. **Body as it is, arms and head on top**: keep everything New Vegas Co-op does, and add where the head and the
   hands are relative to the body. The receiving game bends the character's arms (shoulder to wrist, two bones)
   and turns its head after the game has animated it.

## Decision

Option 2.

- **Sending**: FNVVR (VR mod) gives the head and the hands in the game world through its export `FNVVR_BodyPose`
  (FNVVR `docs/body-pose.md`). FNVVR-Coop-Compat turns them into the body's frame (from where the player stands,
  along their heading) and sends them as a new message `PlayerArms` (about 50 bytes, at most 20 times a second,
  once a second while still; the host passes it on). Without FNVVR or outside VR nothing is sent.
- **Only to those who take them**: each side sends one `PlayerArms` without parts when joining, which says it knows
  the message. Arms go only to those who did. The original New Vegas Co-op logs each such message as unexpected and
  goes on (only this one reaches it), so playing with it stays possible. A PC whose hook could not be installed does
  not say it takes them.
- **Receiving**: after the game's step that follows an actor's animation (`Actor::HandlePostAnimationActions`,
  called for other actors at 0x00947A25 and 0x00978269), the character's upper arm and forearm are turned so that
  the wrist reaches the hand (the elbow bends down and out), the hand turns to where the controller points, and the
  head turns to where the player looks (at most 75 degrees to the side, 60 up or down). With the weapon drawn the
  right hand turns the weapon from where the animation aims it to where the controller points.
- **Smoothed and faded**: the received pose is smoothed (about 60 ms); the arms blend in and out over a third of a
  second. They are left to the animation while the character is down, sits, plays an animation of its own, is
  hidden in a cutscene, is further than `ArmSyncRange`, or when no arms came for 2.5 seconds.
- **Settings** (`NVCoop.ini`): `ArmSync` (1, on), `ArmSyncRange` (3000 game units, about 40 m). With `ArmSync=0`
  the player neither says on joining that they take arms nor sends any, so none come to them either (for a slow
  connection; it applies from the next join). The traffic is small anyway: under 2 KB/s per VR player while moving,
  one message a second while still, nothing without VR.
- **Testing without a second player**: the fake friend gets two modes like its others: `arms` stands facing the
  player and plays a series of named poses (the log says "Arms: now pointing to his left ..."), `mirror` sends the
  player's own arms back as a mirror image.

- **The body's heading** (2026-11-29, after the headset session h17 and run c82): FNVVR turns the player's heading in
  the game with the head, so the head was always about straight ahead relative to it, and the whole character turned
  with the head on the other PCs. FNVVR's export now also gives the body's heading without the head's yaw; the head and
  hands are relative to it, and the player's own character is sent facing it, so that others see a still body and
  a turned head. Without that part (an older FNVVR) it stays as before.

- **Sneaking** (2026-11-29, first real game for two): while the VR player sneaks, their character crouches far lower
  than their head goes (the game lowers the first-person camera only a little, and in VR the player usually stays
  standing), and the hands, placed from the character's feet, ended above its head. Now the height of the sent head
  over the character's head bone is learned while the character stands (slowly, so a short physical crouch does not
  count much); while it sneaks, the hands go down by as much as the sent head is above where the head bone now is
  (at most 80 game units). Before anything is learned, the head is taken to be 6 units over the head bone.
  Headset check h22 (2026-12-01): the height was right, but a hand stretched forward stayed close to the crouched body;
  the player had to reach about 40 cm further than standing. The crouch leans the character's head and shoulders
  forward, so now the head bone's place in front of the feet is learned the same way while standing, and while
  sneaking the hands also go forward by as much as the head bone went (at most 50 game units; 4.5 units in front of
  the feet until learned). Emulator run: the head bone goes about 20 units forward in the crouch, the shoulder about 13.

## Test state

- 2026-11-28, FNVVR emulator (runs c76, c76b): the hook runs on the game's main thread; the fake friend's skeleton has
  all bones; every pose of `arms` shows (arms out, pointing left, right, forward and up, waving, reaching down, the
  head turning and nodding), and `mirror` raises his left arm when the player raises the right. The rest pose with
  the arms down looks stiff (elbows out). The hand stays a fist (fingers do not move).
- A review with fresh context found no blocking problem; fixed: a head or hand turned on top of its animation is not
  added up when the animation leaves the bone alone, the bones are moved under the lock, cached bones are checked by
  name, the hook knows its previous target before patching, and an old pose from FNVVR is not sent.
- 2026-11-29, headset sessions h17 and h17b (FNVVR emulator runs c81, c82, c82b in between): poses, natural arms,
  head, mirror and smoothness all good; the head turn came after the body heading below.
- 2026-11-29, a second review with fresh context: the body heading went out also to players who do not take arms
  (their view of the character then faced the play area's forward, without a turned head); FNVVR's body turns only
  with the stick, so turning round in the room twisted the arms backwards, and walking while looking aside slid the
  character sideways; cached bones could be read after the character was rebuilt. Changed: the body heading goes out
  only while someone takes the arms; the sent body follows the head once it turns farther than `ArmSyncBodyTurn`
  degrees (default 60) and faces the look while moving; the bones are found again each frame.

## Consequences

- Others see a VR player point, wave, aim and look around; their walking, sneaking and other animations stay.
- Fingers do not move (a pointing finger would be a later step), and the body does not lean.
- Character and player differ in size; the hands are placed in game units as FNVVR gives them, and an arm that
  cannot reach is stretched towards the hand.
- The prototype reads bone names of the human skeleton ("Bip01 L UpperArm" and so on); a character without them
  keeps its animation (logged once).
- Whether the hook runs on the game's main thread or another one is logged once ("Arm sync runs on ..."); the
  character's bones are only touched while the game updates that character.
