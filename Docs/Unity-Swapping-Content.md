# Swapping models, sounds, textures and animations (Unity)

Everything here is drag-and-drop. Open the project in Unity (`Unity/` folder in this repo) and use the **Ape Below** menu in the top bar. Nothing is overwritten unless you pick **Setup > Rebuild All Placeholder Content**.

Put your own files anywhere under `Assets/` (for example `Assets/MyArt/`). FBX, OBJ, PNG, JPG, WAV, OGG and MP3 all work.

## Your ape (the player body)

**Ape Below > Player Prefab** opens the player prefab. The `Avatar` object shows the ape in the scene view in a standing pose, so you can see what you are doing.

It has six slots: `Torso`, `Head`, `HandL`, `HandR`, `ArmL`, `ArmR`. Each slot holds a placeholder model as a child.

1. Delete the placeholder child inside a slot.
2. Drag your model from the Project window onto the slot.
3. Move, rotate and scale your model inside the slot until it lines up. The slot itself is moved by the game, your model's offset inside it is kept.
4. Save the prefab (Ctrl+S).

Notes:
- **Arms** stretch from shoulder to wrist. Model an arm 1 m long, pointing along +Z (blue arrow), starting at the slot's origin. The game scales it along Z to fit.
- **Hands** follow the controllers. Use *Left/Right Hand Rotation Offset* on the `Ape Avatar` component if they point the wrong way.
- **Head** is hidden for your own view (other players see it). Untick *Hide Head For Owner* to see it.
- *Avatar Scale*, *Neck Drop*, *Shoulder Offset* and *Wrist Back* on the `Ape Avatar` component reshape the body.
- To use one skinned model instead of parts, put it in `Torso` and leave the other slots empty.

## The monster, glowstones and sounds

**Ape Below > Game Content** selects one asset with every swappable thing:

| Slot | What it does |
|---|---|
| Monster Model | Drag in any model or prefab. The placeholder Hollow is hidden. Use *Position / Rotation / Scale* to fit it (feet on the ground, facing +Z). |
| Monster Material | Optional. Replaces the materials on your monster model. |
| Keep Eye Glow With Custom Model | Keeps the glowing eye light on your model. |
| Monster Idle / Walk / Run / Howl / Catch Anim | Drag in animation clips. They play automatically if your model has an Animator. |
| Monster Walk / Run Anim Speed | The move speed (m/s) at which the walk and run clips look right. |
| Glowstone Model, Glowstone Material | Replace the glowstone look. |
| Cave Ambience, Hand Slap, Glowstone Pickup, Monster Breath Loop, Monster Footstep, Monster Howl, Jumpscare, Heartbeat Loop, Win Sting | Drag in any audio clip. Leave a slot empty for silence. |

**Your own Animator Controller:** if your monster prefab already has an Animator with its own controller, the game keeps it and sets two parameters if they exist: `Speed` (float, m/s) and `State` (int: 0 Dormant, 1 Patrol, 2 Investigate, 3 Chase, 4 Kill).

## Textures and colours

**Ape Below > Materials Folder** shows every material (`M_Cave`, `M_Rock`, `M_Avatar`, `M_Hollow...`, `M_Glowstone`, ...). Select one and:

- drag a texture onto **Base Texture**;
- change **Color** to tint it;
- tick **World-Aligned Texture** for meshes without UVs (the cave and rocks), and set the tile size;
- **Emission** makes it glow.

You can also drag any material straight onto an object in the scene.

## Movement feel

**Ape Below > Locomotion Settings**: arm length, jump strength (*Jump Multiplier*, *Max Jump Speed*), gravity, body size and friction. These match Gorilla-Tag-style movement out of the box. Every field has a tooltip.

## Playing and building

- Press **Play**. The Cave Hunt always starts (turn this off with **Ape Below > Play Button Starts Cave Hunt**).
  - With a headset on Quest Link / SteamVR, you play in VR.
  - Without one, the keyboard and mouse simulator runs: click to lock the mouse, move to look, hold left or right mouse to move a hand, W/S to move it forward and back, R to reset, Esc to free the mouse.
- **Ape Below > Build > Quest APK and Install on Headset** builds and installs on a Quest plugged in by USB (developer mode on).
- **Ape Below > Build > Windows** makes a PC build in `Unity/Builds/Windows`.

## If something breaks

- **Ape Below > Setup > Build Missing Content** recreates any deleted material, prefab or scene without touching the rest.
- **Ape Below > Setup > Check Level** and **Locomotion Self-Test** print a PASS/FAIL report to the Console.
