# Project Jump

**A third-person 3D climbing obstacle course built in Unreal Engine 5.7.**

Climb a procedurally generated course of floating platforms, ledges, and traps. Reach the next checkpoint, don't fall in the water, and keep going up.

![Main menu](docs/screenshots/main-menu.png)

*Play, settings, and credits — built in C++ / Slate, over a live view of the course.*

This is a solo portfolio project by **Tom Pienkowski**. The original gameplay code and editor scripts are MIT-licensed; third-party assets and Unreal template content have their own terms ([LICENSE](LICENSE), [THIRD_PARTY.md](THIRD_PARTY.md)).

## Features

- **Procedurally generated climbing course** — an editor Python script (`Scripts/BuildCourse.py`) lays out the nature-themed course: platforms, checkpoints, hazards, pickups, and set dressing.
- **Moving, rotating, disappearing, and crumbling platforms** with telegraphing so the rhythm of a jump stays readable.
- **Ledge grab and mantle** — catch a lip while falling, hang, then pull up. Holding jump while hanging starts the climb, not a mid-air hop.
- **Sprint** and **hold-to-repeat jump** (keep holding space to hop again on landing). Variable jump height still works on a short tap.
- **Health and respawn** — damage from traps and turrets, health pickups, regen over time on some pickups, fall penalties that are never instantly lethal, and instant-kill water. A checkpoint subsystem restores you at the last valid flag.
- **Power-ups** — speed boost and jump boost, shown on the HUD.
- **Altitude-scaled turrets** with a visible charge-up before each shot, plus spike pads, flame jets, and pendulum traps.
- **Main menu** with settings (including audio) and credits, plus an in-game pause menu.
- **Music and SFX** — CC0 course/menu music and procedurally generated sound effects (jump, land, footsteps, traps, ambience).

![Course overview](docs/screenshots/course-overview.png)

*The climbing route, with turrets, checkpoints, and a finish flag above the clouds.*

![Platforms, pickups, and a turret](docs/screenshots/platforms-and-turrets.png)

*Moving/hazard platforms, pickups, and a wood-built turret against the cliffside.*

![Waterfall, health pickup, and HUD](docs/screenshots/waterfall-and-health.png)

*Health pickup beside a waterfall. The HUD shows health, run time, and altitude.*

![Player character](docs/screenshots/character.png)

*Screenshot from a local build that used an Epic MetaHuman and Fab clothing. Those assets are **not** in this repository (see below). The public project plays as a CC0 hero mesh.*

## Tech stack

- Unreal Engine **5.7**
- Gameplay in **C++** (Enhanced Input, character movement, world subsystem, Slate menus, HUD)
- **Python** editor scripting to build and verify the course
- **Git LFS** for `.uasset` / `.umap` and audio

## Architecture

The runtime module is `ProjectJump`. A short map of the main classes:

| Class | Role |
| --- | --- |
| `AProjectJumpCharacter` | Player pawn: movement, sprint, jumping (including hold-to-repeat), health, power-up timers, **ledge grab / hang / mantle**, and optional MetaHuman attach (skipped when those assets are missing). |
| `AProjectJumpPlayerController` | Player controller; also hosts development screenshot / input helpers. |
| `AProjectJumpGameMode` | Game mode for the course. |
| `AMainMenuGameMode` | Startup map game mode; plays menu music and hosts the menu. |
| `UPJMenu` / `UPJSettings` | Main, pause, settings, and credits UI (Slate). |
| `UJumpCourseSubsystem` | World subsystem: active checkpoint, respawn, run timer, finish state. |
| `AJumpHUD` | Health bar, damage/heal flash, boost chips, time and altitude. |
| `AJumpPlatformBase` | Shared base for course platforms. |
| `AMovingPlatform`, `ARotatingPlatform`, `ADisappearingPlatform`, `ACrumblingPlatform` | Platform behaviours. |
| `ASpikeTrap`, `AFlameJet`, `APendulumTrap`, `AKillZone` | Hazards (flame jets telegraph before they fire). |
| `ATurretBot` / `ATurretProjectile` | Altitude-scaled turrets with a charged, telegraphed shot. |
| `APowerUpPickup` | Health, speed, and jump pickups. |
| `ACheckpoint`, `AFinishLine` | Progress and goal triggers. |
| `AAmbientLoop` | Looping 2D or 3D ambience (wind, birds, waterfall). |
| `JumpAudio` | Lazy-loaded 2D/3D sound and music helper (`/Game/Audio/S_<Name>`). |
| `AScatterActor` | Editor/runtime helper used when dressing the course. |

Course layout is data in the map, generated (and re-generated) by `Scripts/BuildCourse.py`. `Scripts/VerifyCourse.py` checks the built level. Other kept tools include `BuildMenuMap.py`, `ImportNature.py`, `ImportBlocks.py`, `ImportAudio.py`, `FetchPolyHaven.py`, and `NatureTerrain.py`.

## Character fallback (important)

This public repo **does not include** Epic MetaHuman character assets or Fab MetaHuman clothing. Those packages are not freely redistributable.

`AProjectJumpCharacter::BeginPlay` tries to spawn `BP_MHC_Climber` only when it is present. If that class fails to load — as it will with this tree — the pawn **keeps the CC0 Hero** already assigned on `BP_ThirdPersonCharacter` (`/Game/Characters/Hero/man_rigged` with `ABP_Unarmed_HERO`). You can also launch with:

- `-PJNoMetaHuman` — skip the MetaHuman path (same fallback)
- `-PJMannequin` — use the stock Quinn mannequin instead

The game is playable without the excluded assets. If the editor prompts about missing **MetaHuman** or **MetaHumanCharacter** plugins, disable them and continue.

## How to build and run

**Requirements**

- [Unreal Engine 5.7](https://www.unrealengine.com/) (Epic Games Launcher)
- Visual Studio 2022 with the C++ game-development workload (to compile the project module)
- Git and [Git LFS](https://git-lfs.com/)

**Clone**

```bash
git lfs install
git clone https://github.com/tpienkowski82/ProjectJump.git
```

A normal `git clone` after `git lfs install` should pull the LFS assets (maps, meshes, audio). If a map or mesh is only a tiny pointer file, run `git lfs pull`.

**Open**

1. Double-click `ProjectJump.uproject`, or open it from the Epic Launcher / Unreal.
2. Let it compile the `ProjectJump` C++ module on first launch.
3. If you are asked about missing MetaHuman plugins, disable them.
4. The default map is `Content/Maps/MainMenu`. Press Play, then **Play** in the menu to load `ObstacleCourse_Nature`.

**Controls:** WASD move · Space jump (hold to keep jumping) · Shift sprint · Esc pause

**Rebuilding the course** (optional, from the Unreal Python console or a commandlet):

```text
# See the header comment in Scripts/BuildCourse.py
# Re-running the generator over an already-loaded material set can crash UE 5.7's Python layer;
# follow the script's notes before you regenerate.
```

## Repository layout

```text
Source/ProjectJump/   C++ gameplay module
Scripts/              Editor Python and helper scripts (course build/import)
Content/              Maps, audio, nature assets, hero / mannequin / input
SourceAudio/          WAV sources and synth.py (the SFX generator)
Config/               Project default INI files
docs/screenshots/     Images used in this README
```

Generated folders (`Binaries`, `Intermediate`, `Saved`, `DerivedDataCache`) are not versioned. After a compile they will be created locally.

## Credits and licenses

See **[THIRD_PARTY.md](THIRD_PARTY.md)** for the full list. In short:

- Nature textures and models: [Poly Haven](https://polyhaven.com/), CC0
- Fallback hero mesh: CC0 rigged male base (`man-base-character-rigged`)
- Alternate character kit: [Quaternius Universal Base Characters](https://quaternius.com/), CC0
- Music: "Hope (Orchestral battle music)" by MintoDog and "Treasure Hunter" by TAD, CC0 via [OpenGameArt](https://opengameart.org/)
- Sound effects: original procedural work, CC0
- Mannequins, Third Person template, and retargeted template animations: Epic Games, under the Unreal Engine License Agreement

## What I learned

> ## What I Learned

Project Jump started as a way for me to challenge myself and learn more about game development using Unreal Engine 5, C++, and Python. Going into this project, I had a basic understanding of programming, but developing a game from the ground up taught me how different systems need to work together to create a playable experience.

Throughout development, I learned how to implement character movement, ledge grabbing, platform mechanics, health systems, checkpoints, power-ups, and user interfaces. I also learned how to use Python to automate level generation, which made building and modifying the course much more efficient.

One of the biggest challenges was troubleshooting problems and understanding why certain mechanics did not work as expected. A lot of the development process involved researching, experimenting, testing, and making adjustments until things worked properly. This helped me become more comfortable with debugging, organizing my code, and breaking larger problems into smaller, more manageable tasks.

While there is still plenty for me to learn, I am proud of how far this project has come. Taking an initial idea and turning it into a playable game on my own has given me more confidence in my programming abilities. I look forward to continuing to improve my skills and applying what I have learned to future projects.

## License

Original source code and original project files: [MIT](LICENSE), © 2026 Tom Pienkowski.

Third-party and engine content: [THIRD_PARTY.md](THIRD_PARTY.md). The MIT license does not relicense those assets.
