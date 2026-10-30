# Museum blockout P01 integration

Open `Catch_It.uproject` with Unreal Engine 5.6. Build the existing Catch_It C++ module when prompted. The editor startup and default game map are `/Game/Maps/L_Museum_FinalBase_P01`.

The map and its material packages retain their original `/Game` paths so references resolve. It uses Engine BasicShapes meshes, 11 MuseumTest materials and 4 MuseumFinalBase materials. Original template assets, source code and the global TopDown GameMode are preserved. Unreal assets use the repository's existing Git LFS rules.

This is a level blockout, not a completed multiplayer game. Existing static character models and the auto-activated local camera are scale/preview helpers. Character integration should remove those models and disable `CAM_FinalBase_Local` auto activation in favor of the team's pawn-follow camera. The template click-to-move behavior also needs navigation bounds/build before pathfinding testing; no new character or movement system is included here.

Search furniture, hiding objects, exit doors and vault windows are physical proxies with role/socket tags. Runtime interaction, randomized placement, loot, thief-only traversal, round timing and per-player visibility require the team's systems. No HUD or gameplay rules are changed by this import.

`MuseumFinalBase_P01.md` describes layout and handoff. `museum_finalbase_unreal_validation.json` records validation of the source blockout before migration. It must not be read as a completed two-player test of Catch_It. The optional builder/verification scripts under `Scripts/MuseumBlockout` require Unreal's Python Editor Script Plugin; enabling it is not required to open or use the map. Back up/duplicate a manually edited map before regenerating.
