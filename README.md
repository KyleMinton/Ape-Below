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

## Conventions

- C++ class prefix: `AB` (e.g. `AABVRPawn`, `UABPhysicalLocomotionComponent`).
- C++ lives in `Source/ApeBelow/<System>/`; content in `Content/ApeBelow/<System>/`.
- Server-authoritative gameplay: only code under `HasAuthority()` changes money, XP, ore or progression.
- Every living creature is a type of monkey.
