# Hypertweaks

![Hypertweaks](docs/media/banner.png)

An unofficial [Satisfactory](https://www.satisfactorygame.com/) mod with quality of life tweaks in one place: a bigger inventory and stacks, gentler falls and healing, a faster HUB pod, taller conveyor lifts and resource node purity. Each has its own setting, kept in each save, and they are all off until you change one.

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers. In beta.

## Get started

1. Open pause menu > **Session Settings** > **Hypertweaks**. The settings are on the new game screen too.
2. Change the ones you want. There is nothing to research or build.

| Setting | Range | Off | What it does |
| --- | --- | --- | --- |
| Extra inventory slots | 0 to 300 | 0 | Added to the slots you have unlocked, for every player. |
| Stack size multiplier | 1 to 100 | 1 | More of each item per slot, everywhere: inventories, containers, machines and vehicles. Fluids and one-per-slot items such as equipment don't change. |
| Fall damage (%) | 0 to 100 | 100 | Damage you take from falling. 0 is none. |
| Health regeneration speed (%) | 100 to 2,000 | 100 | How fast you heal by yourself. |
| Healing slowdown (%) | 0 to 100 | 100 | The game heals you slower the healthier you are. 0 keeps its fastest rate all the way to full. |
| Healing wait after damage (%) | 0 to 100 | 100 | How long healing pauses after you take damage. 0 is no wait. |
| HUB pod return time (%) | 0 to 100 | 100 | How long the freight pod is away after a milestone. 0 is straight back. MAM research isn't affected. |
| Highest conveyor lift (m) | 0 to 1,000 | 0 | How tall one lift can be. Below the game's own limit (about 48 m) it changes nothing. |
| Resource node purity | as on the map, all impure, all normal or all pure | as on the map | Every resource node, well and geyser, in saves you have already started too. |

Settings apply straight away, except two:

- **Stack size:** save and load afterwards, so machines and items already on belts pick it up.
- **HUB pod return time:** applies from the next launch.

**Nothing is deleted when you turn a setting down.** Extra slots stay up to your last full one, overfull stacks stay until you use them up, and lifts already built stay.

**Node purity isn't written to your save.** Set it back to "As on the map" and the map's own purity returns. Nodes whose purity the game's own node settings changed when the save was created keep it.

**Before you uninstall,** empty the extra slots, then set the slots to 0 and the stack size to 1.

[Report a problem](https://github.com/josh-tf/hypertweaks/issues)

Use the same mod version on host and clients, and keep a backup of saves you test with. Clients follow the host's settings.

## See also

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)** ([GitHub](https://github.com/josh-tf/hyperbelt)): six tiers of conveyor belt and lift, up to 240,000 items a minute.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)** ([GitHub](https://github.com/josh-tf/teleport-logistics)): send items and fluids between distant factories over named routes, and travel between your outposts.
- **[Hyperdepot](https://github.com/josh-tf/hyperdepot)**: a bigger, faster Dimensional Depot that feeds your belts.

## Development

```sh
bash scripts/build.sh
```

`scripts/self-test.sh` builds a version for the Linux dedicated server that checks every setting in the game 20 seconds after a save loads, and logs `SELFTEST pass` or `FAIL` lines. Never ship that build.

The banner and logo in `docs/media` come from `scripts/make-media.py` (renders, Blender 4.3) and `node scripts/make-banner.mjs` (layout). `scripts/make-icon.py` draws the mod icon.

## Credits

Satisfactory and FICSIT belong to Coffee Stain.
