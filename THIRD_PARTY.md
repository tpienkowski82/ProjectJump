# Third-party content

Project Jump's original C++/Python source and original project files are MIT-licensed (see [LICENSE](LICENSE)). This file lists third-party assets and engine content shipped in the repository, or used in development but **not** redistributed here.

Nothing in the MIT license relicenses the items below. If you clone this project, you still need a licensed copy of Unreal Engine 5.7, and you must follow each asset's own terms.

## Included in this repository

### Unreal Engine 5 Third Person template (Epic Games)

- **What:** Mannequin meshes and animations (`Content/Characters/Mannequins`), Third Person blueprints and input (`Content/ThirdPerson`, `Content/Input`), and related template helpers such as `Content/LevelPrototyping`.
- **Used for:** The animation blueprint (`ABP_Unarmed`) that drives the player, IK retarget sources, and the default Third Person character/game-mode setup the C++ classes extend.
- **License:** [Unreal Engine License Agreement](https://www.unrealengine.com/eula). These assets are Epic's Licensed Technology. They may be used and shared as part of an Unreal Engine project under that agreement; they are **not** MIT-licensed and are not placed in the public domain.
- **Note:** Recipients must install Unreal Engine 5.7 themselves. This repository does not include the engine.

### Hero fallback character (CC0)

- **What:** `Content/Characters/Hero` — skeletal mesh `man_rigged`, textures named `man-base-character-rigged_*`, plus included walk/run clips. When the MetaHuman is absent (as in this public repo), `AProjectJumpCharacter` keeps this mesh, which is the default on `BP_ThirdPersonCharacter`.
- **License:** CC0 1.0 (public domain dedication), consistent with the project's "CC0 hero" fallback.
- **Source:** Import names match [Grab3D Man Base Mesh](https://grab3d.com/models/characters/man-base-character/) (CC0 1.0, rigged download with walk and run).
- **Animations:** Locomotion, jump, and land sequences under `Content/Characters/Hero/Anims` were retargeted from the Unreal mannequin animation set and remain Epic template content (see above), not CC0.

### Quaternius Universal Base Characters (CC0)

- **What:** `Content/Characters/Quaternius` — Superhero Male FullBody mesh, textures, and retargeted animation assets used during earlier character work and still available in the project.
- **Source:** [Quaternius — Universal Base Characters](https://quaternius.com/packs/universalbasecharacters.html) (standard / free portion of the kit).
- **License:** CC0 1.0. A copy of the pack's license text is in [docs/licenses/LICENSE_Quaternius_UniversalBaseCharacters_CC0.txt](docs/licenses/LICENSE_Quaternius_UniversalBaseCharacters_CC0.txt).
- **Animations:** As with the Hero, `*_QSH` animation sequences were retargeted from Unreal mannequin animations and remain Epic template content.

### Poly Haven textures and models (CC0)

- **What:** Nature environment in `Content/Nature` (terrain textures and vegetation/rock models) and the optional climber outfit material `Content/Characters/Outfit/M_ClimberOutfit` (linen / denim / leather, applied with `-PJOutfit`).
- **Source:** [polyhaven.com](https://polyhaven.com/license) (all Poly Haven assets are CC0 1.0).
- **Textures:** aerial_grass_rock, brown_planks_05, cliff_side, forrest_ground_01, grass_path_2, mossy_rock, pine_bark, rock_face, brown_leather, denim_fabric, rough_linen (2K).
- **Models:** fern_02, fir_sapling, jacaranda_tree, pine_sapling_small, rock_07, rock_09, rock_moss_set_01, rock_moss_set_02, shrub_02, shrub_03, stone_01, tree_stump_01.
- **License:** [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Attribution is not required; it is given here with thanks.
- **Re-import:** `Scripts/FetchPolyHaven.py` and `Scripts/ImportNature.py` document how these were fetched and imported. The raw download pack under `ThirdParty/PolyHaven` is **not** in this repo (the imported `Content/` assets are sufficient).

### Music (OpenGameArt, CC0)

- **Course theme:** "Hope (Orchestral battle music)" by MintoDog — CC0, [OpenGameArt](https://opengameart.org/).
- **Menu theme:** "Treasure Hunter" by TAD — CC0, [OpenGameArt](https://opengameart.org/).
- Shipped as `Content/Audio` sound waves (and `SourceAudio/music_course.wav`, `SourceAudio/music_menu.wav`).

### Sound effects (original, CC0)

- Jump, land, footsteps, traps, turrets, pickups, and ambience were procedurally generated for this project (`SourceAudio/synth.py`) and are released CC0 / public domain by Tom Pienkowski.

## Used in development, not redistributed here

### Epic MetaHuman character

- A MetaHuman (`Content/Characters/MetaHuman`, including `MHC_Climber` / `BP_MHC_Climber`) can drive the local player mesh when those assets and the MetaHuman plugins are present.
- **Not included** in this public repository. MetaHuman content is licensed by Epic and is not freely redistributable as source assets.
- If the MetaHuman class cannot be loaded, the game logs a warning and **keeps the CC0 Hero** already set on the character blueprint. You can also launch with `-PJNoMetaHuman` or `-PJMannequin` (Quinn).
- If the editor asks about missing **MetaHuman** or **MetaHumanCharacter** plugins on first open, disable them and continue. The `.uproject` may still list those plugins because they are used in the author's local build; they are not required to play the game.

### Fab / Epic Marketplace MetaHuman clothing

- Hoodie, Cargo Pants, and Hightops from Fab (`Content/Outfits`, including `OA_*` outfit assets) were used on the local MetaHuman.
- **Not included** here. Fab / Marketplace assets generally may not be redistributed in a public source repository.
- A development screenshot in `docs/screenshots/character.png` shows that local MetaHuman + clothing look. The screenshot itself is fine to share; the underlying assets are not in this repo.

## Engine

Project Jump targets **Unreal Engine 5.7**. Unreal Engine is copyright Epic Games, Inc. Using this project requires agreeing to the Unreal Engine License Agreement.
