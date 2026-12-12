# Hypertweaks

![Hypertweaks](docs/media/banner.png)

Quality of life tweaks for Satisfactory in one mod. Each has its own setting, and they are all off until you change one.

## Settings (pause menu > Session Settings > Hypertweaks, also on the new game screen)

| Setting | Range | Off | What it does |
| --- | --- | --- | --- |
| Extra inventory slots | 0–300 | 0 | Added to the slots you have unlocked, for every player. |
| Stack size multiplier | 1–100 | 1 | More of each item per slot, everywhere. Fluids and one-per-slot items such as equipment don't change. |
| Fall damage (%) | 0–100 | 100 | 0 is none. |
| Health regeneration speed (%) | 100–2000 | 100 | How fast you heal by yourself. |
| Healing slowdown (%) | 0–100 | 100 | The game heals you slower the healthier you are. 0 keeps its fastest rate all the way to full. |
| Healing wait after damage (%) | 0–100 | 100 | 0 starts healing straight away. |
| HUB pod return time (%) | 0–100 | 100 | 0 is straight back. MAM research isn't affected. |
| Highest conveyor lift (m) | 0–1000 | 0 | Below the game's own limit (about 48 m) it changes nothing. |
| Resource node purity | map, impure, normal, pure | map | Every node, well and geyser, in existing saves too. |

Settings are kept in each save and multiplayer clients follow the host's. They apply straight away, except:

- **Stack size:** save and load afterwards, so machines and items already on belts pick it up.
- **HUB pod:** from the next launch.

Good to know:

- **Nothing is deleted when you turn a setting down.** Extra slots stay up to your last full one, and overfull stacks stay until you use them up.
- **Before you uninstall,** empty the extra slots, and set the slots to 0 and the stack size to 1.
- **Node purity isn't written to your save.** Nodes whose purity the game's own node settings changed when the save was created keep it.

Requires [SML](https://ficsit.app/mod/SML) 3.12.1+. Use the same version on the host and every client.

## Development

- `scripts/build.sh` builds the release zips (toolchain in `~/development/satisfactory/.toolchains`).
- `scripts/self-test.sh` builds a server-only version that checks every setting in game 20 s after a save loads, and logs `SELFTEST pass` or `FAIL` lines. Never ship that build.
- Art: `blender -b --factory-startup --python scripts/make-media.py`, then `node scripts/make-banner.mjs` for the banner and logo. `scripts/make-icon.py` draws the mod icon.

## Ideas for later

Leave a hypertube anywhere, chainsaw radius, area dismantle, conveyor pole removal, no grass under buildings.
