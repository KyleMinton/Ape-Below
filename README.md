# Ape Below

Original multiplayer VR horror mining game. Unreal Engine 5.7, C++ and Blueprints, OpenXR.
Targets Quest 2, Quest 3/3S (standalone) and PCVR, with cross-play.

Plan: see the "Ape Below: Architecture & Phase 1 Plan" doc in the project.

## Setup (Windows)

1. Install Unreal Engine 5.7 (Epic Games Launcher), Visual Studio 2022 with the
   "Game development with C++" workload, Git and Git LFS.
2. `git lfs install`, then clone this repository.
3. Right-click `ApeBelow.uproject` > Generate Visual Studio project files.
4. Open `ApeBelow.sln`, set configuration to `Development Editor`, build, then run.

## Unity version (`Unity/` folder)

A Unity 6 remake of the Cave Hunt slice lives in `Unity/` (branch `unity/port`). The Unreal project is unchanged.

1. Install Unity 6 (6000.0.17f1 or newer 6000.0) with **Android Build Support** (OpenJDK, SDK & NDK).
2. Unity Hub > Add > select the `Unity` folder, open it, press **Play**.
3. Everything swappable (player parts, monster, sounds, textures, animations) is under the **Ape Below** menu.
   See `Docs/Unity-Swapping-Content.md`.

Command-line checks (from the repo root, `U` = path to Unity.exe):

```
"$U" -batchmode -projectPath Unity -executeMethod ApeBelow.EditorTools.LocomotionSelfTest.RunBatch -logFile loco.log
"$U" -batchmode -quit -projectPath Unity -executeMethod ApeBelow.EditorTools.BuildTools.BuildQuest -logFile quest.log
```

## Conventions

- C++ class prefix: `AB` (e.g. `AABVRPawn`, `UABPhysicalLocomotionComponent`).
- C++ lives in `Source/ApeBelow/<System>/`; content in `Content/ApeBelow/<System>/`.
- Server-authoritative gameplay: only code under `HasAuthority()` changes money, XP, ore or progression.
- Every living creature is a type of monkey.
