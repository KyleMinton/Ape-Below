# Swapping models, textures, sounds and animations

The player's gibbon body lives in **`Content/ApeBelow/Core/BP_ABVRPawn`** (see below).
Everything else the game spawns from code reads one asset:
**`Content/ApeBelow/Data/DA_GameContent`**. Open it, then drag your own asset into a slot.
To go back to the placeholder, clear the slot (the little arrow next to it resets it).
Changes show up the next time you press Play. You don't need to recompile.

## Player model

Open `BP_ABVRPawn`. In the Components list, under **Avatar**, are the parts: **AvatarTorso,
AvatarHead, AvatarHandL, AvatarHandR, AvatarArmL, AvatarArmR**. The viewport shows them
standing on the floor. Click a part and change its Static Mesh or Materials in Details.

- Pivots: torso at the neck, head at its centre, hands at the palm with fingers along +X.
  Model the arm 100 cm long along +X: it gets stretched from shoulder to wrist.
- **Move, rotate or scale a part right in the viewport** to fit it. In game the parts follow
  your headset and hands, and each part keeps the offset you gave it from where it started.
- For bigger changes, click **Avatar** and change Neck Drop, Head Back, Shoulder Offset,
  Wrist Back, Hand Rotation Offsets or Avatar Scale. These apply in game (the viewport pose
  doesn't redraw for them).
- Clear a part's mesh to hide it. With no hand meshes you get plain sphere hands.

## Other models

1. Drag your `.fbx` into the Content Browser (a good place is `Content/ApeBelow/Custom/`).
   Tick **Import Materials** and **Import Textures** so your textures come in with it.
2. Put the mesh in the matching slot of `DA_GameContent`.

| Slot | Notes |
|---|---|
| Monster: Skeletal Mesh | A rigged monster. If you set it, it's used instead of the placeholder shapes. |
| Monster: Static Mesh | An unrigged monster (it glides and bobs). |
| Monster Mesh Transform | Moves, turns and scales your monster model. Its feet go at Z = -115. Models from Blender usually need Yaw -90 to face forward. |
| Glowstone Mesh | The pickup crystal. It's still tinted and glowing per stone unless you set Glowstone Material. |

Level pieces (the cave, rocks, stalagmites, the lift) are ordinary actors in `L_CaveHunt`.
To swap one, select it in the level and change its Static Mesh in the Details panel.
To swap every rock at once, select them all first (right-click one > Select > Select All Matching).

## Textures and materials

- **Your model came with textures:** leave its Material slot empty. The game keeps the
  materials your model was imported with.
- **Put a texture on our placeholder art:** open the material instance in
  `Content/ApeBelow/Materials` and set **BaseTexture**:
  - `MI_Cave` is the cave walls. It uses world-aligned mapping, so it works without UVs.
    **WorldTextureSize** is how many cm one copy of the texture covers.
  - `MI_Rock` is rocks and stalagmites (also world-aligned).
  - `MI_Avatar` is the gibbon parts. `MI_Glowstone` is the crystals.
  - **TextureScale** tiles UV textures. **Color** tints everything. **Roughness** sets how shiny it is.
- **Force a material** on the monster or glowstone: use the `... Material` slot in `DA_GameContent`. For the player, set it on the part in `BP_ABVRPawn`.

## Sounds

Drag a `.wav` into the Content Browser, then put it in a slot under **4 Sounds**.
- These slots loop: **Cave Ambience**, **Monster Breath Loop**, **Heartbeat Loop**.
  For each, open the Sound Wave and tick **Looping**.
- Sound Cues and MetaSounds work in any slot too, if you want randomised variations.
- Cave Ambience Volume sets the background level.

## Animations (monster)

1. Import your rigged monster `.fbx` (Skeletal Mesh), then import each animation `.fbx`.
   For the animations, pick the monster's Skeleton in the import dialog.
2. In `DA_GameContent`:
   - set **Monster Skeletal Mesh**
   - fill any of the animation slots under **2b Monster Animations**:
     - **Idle**: standing or sleeping, loops
     - **Walk**: patrolling and searching, loops, and its speed follows how fast it moves
     - **Run**: chasing, loops, and its speed follows how fast it moves
     - **Howl**: plays once when it wakes up or spots you
     - **Catch**: plays once during the jumpscare and holds on its last frame
   - Empty slots fall back to the closest one (no Run → Walk is used, and so on).
   - **Walk/Run Anim Speed**: the movement speed (cm/s) at which those clips play at normal rate.
     Raise it if the feet slide forward, lower it if they look like they're running in place.
3. **Advanced:** make your own **Animation Blueprint** for the monster's skeleton and put it in
   **Monster Anim Blueprint**. In it, use *Try Get Pawn Owner > Cast to ABHollowApe* to read
   *Get Velocity* and *Get Hollow State* (Dormant / Patrol / Investigate / Chase / Kill).

The player avatar isn't rigged yet: its arms are placed straight from your controllers.
Once there's a rigged gibbon, its animations can get slots here the same way.

## Body collision

The player's body is a capsule that hangs from the head, so the avatar's torso stands on the floor.
You can tune it in `DA_LocomotionSettings`:
- **Body Height**: how far the capsule reaches below the head. Default 60.
  Set it to 0 to go back to the old head-only sphere.
- **Body Radius**: how thick the capsule is.
