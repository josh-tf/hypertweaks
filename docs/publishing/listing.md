<!-- ficsit.app listing for Hypertweaks. Short description (max 128 characters):
Bigger inventory and stacks, longer belts, faster crafting and movement, time and weather, and more. All off by default.
-->
<img alt="Hypertweaks" src="https://raw.githubusercontent.com/josh-tf/hypertweaks/main/docs/media/banner.png" width="860">

**Quality of life tweaks in one mod, all off until you change one.**

45 settings for your inventory, health, building, movement and more, plus chat commands for the time and weather. Use one or use them all: each is kept in the save, and the host's settings apply to everyone.

## Quick start

1. Open pause menu > **Mod Savegame Settings** > **Hypertweaks**. The settings are on the new game screen too.
2. Change the ones you want. There is nothing to research or build.

## Settings

Until you change it, a percentage is 100 (0 for health after dying) and everything else is 0, 1 or off, which is the game as it comes.

### Inventory

| Setting | Range | What it does |
| --- | --- | --- |
| **Extra inventory slots** | 0 to 500 | Added to the slots you have unlocked, for every player. |
| **Stack size multiplier** | 1 to 100 | Bigger stacks everywhere, machines and vehicles included. Not fluids or equipment. |

### Health

| Setting | Range | What it does |
| --- | --- | --- |
| **Fall damage** | 0 to 100% | 0 is none. |
| **Health regeneration speed** | 100 to 2,000% | How fast you heal by yourself. |
| **Healing slowdown** | 0 to 100% | The game heals you slower as you near full health. 0 keeps the fastest rate. |
| **Healing wait after damage** | 0 to 100% | 0 is no wait. |
| **Radiation damage** | 0 to 100% | 0 is none. |
| **Health after dying** | 0 to 100% | How much health you come back with. The game gives you 30%; a lower number changes nothing. |

### Progress

| Setting | Range | What it does |
| --- | --- | --- |
| **HUB pod return time** | 0 to 100% | 0 brings the pod straight back after a milestone. |
| **MAM research time** | 0 to 100% | 0 is instant, hard drives included. |
| **Hand crafting speed** | 100 to 2,000% | At the Craft Bench and Equipment Workshop. Costs don't change. |

### Building

| Setting | Range | What it does |
| --- | --- | --- |
| **Highest conveyor lift** | 0 to 1,000 m | The game stops at about 48 m. |
| **Longest belt, pipe and rail** | 0 to 500 m | The game stops at 56 m for belts and pipes, 100 m for hypertubes and rails. |
| **Belts without poles** | off or on | Poles and mounts aren't built or charged for. |
| **Pipes without supports** | off or on | The same for pipes and hypertubes. |
| **Longest power line** | 0 to 1,000 m | Between power towers too. |
| **Power lines per connection** | 0 to 100 | On power poles, machines and every other power connection. |
| **Mass dismantle limit** | 0 to 1,000 | The game stops at 50. |
| **Rotate foundations by 1°** | off or on | Foundations and ramps turn one degree at a time while you hold the key that snaps to guidelines and scroll. |
| **Longest zoop** | 0 to 50 | How many buildings one zoop can place in a row. Below the game's own limit it changes nothing. A big zoop can freeze the game for a moment. |
| **Zoop two ways at once** | off or on | Zoop foundations, ramps and walkways forward and sideways at the same time, and walls sideways and up, for a whole floor or wall in one go. |

These lengths and limits only ever raise the game's own; a lower number changes nothing.

### Movement and reach

| Setting | Range | What it does |
| --- | --- | --- |
| **Movement speed** | 100 to 500% | Walking and sprinting. Blade Runners still add their boost. |
| **Jump height** | 100 to 500% | Landing back on level ground doesn't hurt, even at 500. |
| **Ladder speed** | 100 to 500% | |
| **Zipline speed** | 100 to 500% | |
| **Flying speed** | 100 to 500% | Hoverpacks and the game's flight mode, not jetpacks. |
| **Reach** | 100 to 500% | How far away you can use, open and pick up things. Building and dismantling don't change. |

### Hypertubes and hoverpack

| Setting | Range | What it does |
| --- | --- | --- |
| **Hypertube lowest speed** | 100 to 2,000% | The slowest you can go in a hypertube, which is also how fast you climb in one. |
| **Hypertube acceleration** | 100 to 2,000% | How quickly hypertubes speed you up. |
| **Hypertube gravity** | 0 to 200% | How much you slow down going up and speed up going down. 0 is not at all. |
| **Hypertube friction** | 0 to 100% | How much hypertubes slow you down as you go faster. 0 is not at all. |
| **Hypertube slowdown in bends** | 0 to 100% | How much bends slow you down. 0 is not at all. |
| **Leave hypertubes anywhere** | off or on | Press K inside a hypertube to drop out of it right there. You can change the key in the game's key settings. |
| **Hoverpack power range** | 100 to 1,000% | How far from a power connection the hoverpack still works. |
| **Hoverpack acceleration** | 100 to 1,000% | How quickly the hoverpack gets up to speed, on top of the flying speed setting. |
| **Hoverpack sprint speed** | 100 to 500% | How fast the hoverpack flies while you sprint, on top of the flying speed setting. |
| **Hoverpack braking** | 100 to 1,000% | How quickly the hoverpack stops when you let go. Higher drifts less, but also lowers the top speed unless you raise the acceleration too. |

### World

| Setting | Range | What it does |
| --- | --- | --- |
| **Resource node purity** | as on the map, all impure, all normal or all pure | Every node, well and geyser, in saves you have already started too. |
| **Day length** | 10 to 1,000% | |
| **Night length** | 0 to 1,000% | 0 passes in about 3 seconds. |
| **Plant regrowth time** | 0 to 100% | For berries, nuts, mushrooms and other plants you pick. 0 is the next day. |
| **No grass under buildings** | off or on | Grass and small plants no longer grow through foundations, machines and other buildings. They come back when you dismantle or turn this off. Trees, and plants on cliffs and rocks, stay. |

### Chainsaw

| Setting | Range | What it does |
| --- | --- | --- |
| **Clearing radius** | 100 to 1,000% | How far around a tree it also clears plants. |
| **Cutting time** | 0 to 100% | 0 is almost instant. |
| **Burns any fuel** | off or on | When its own fuel runs out, it burns any other solid or packaged fuel you carry, weakest first. Never nuclear fuel rods. |

## Time and weather

Type `/time` or `/weather` in the chat to open a small window. Set the time and lock it there, or pick a weather, which stays until you pick Automatic.

| Command | What it does |
| --- | --- |
| `/time 19:30` | Sets the time straight away. |
| `/time lock`, `/time unlock` | Stops the time, or starts it again. |
| `/weather clear` | Holds that weather. Also `overcast`, `rain` and `storm`. |
| `/weather auto` | Lets the game change the weather again. |

Both are kept in the save and apply to everyone, and any player can change them. While the time is locked no days pass, so plants don't grow back. To turn the commands off on a server, add `"Hypertweaks:time"` and `"Hypertweaks:weather"` to `disabledChatCommands` in `FactoryGame/Configs/SML.cfg`.

## Good to know

Settings apply straight away, except:

- **Stack size:** save and load afterwards, so machines and items already on belts pick it up.
- **HUB pod return time and MAM research time:** apply from the next launch or research you start.
- **Lengths, zoop, foundation rotation, belts without poles, pipes without supports and mass dismantle:** apply the next time you pick that building or switch to dismantling.

**Nothing is deleted when you turn a setting down.** Extra slots stay up to your last full one, overfull stacks stay until you use them up, and anything already built stays.

**Node purity isn't written to your save.** Set it back to "As on the map" and the map's own purity returns. Nodes whose purity the game's own node settings changed when the save was created keep it.

**Before you uninstall,** empty the extra slots, then set the slots to 0 and the stack size to 1.

## Compatibility

Built for Satisfactory 1.2.6 (CL520140) with SML 3.12.1. Windows client, plus Windows and Linux dedicated servers; use the same mod version on host and clients. Clients follow the host's settings. Beta: keep a backup of your saves.

## Learn more

[Source](https://github.com/josh-tf/hypertweaks) · [Report a problem](https://github.com/josh-tf/hypertweaks/issues)

Got an idea for a mod? Email me at `satisfactory (at) josh.tf` and I'll look into it.

## Help translate

Versions after 0.3.1 follow your game's language. Hypertweaks comes in English, German, French, Italian, Spanish, Brazilian Portuguese, Polish, Russian, Ukrainian, Japanese, Korean, and Simplified and Traditional Chinese.

The translations are AI-made, so some lines may sound wrong. Fixes and new languages are welcome:

- **On GitHub:** edit your language's file in [translations](https://github.com/josh-tf/hypertweaks/tree/main/translations) and open a pull request. For a new language, copy `en.po` and fill in each `msgstr`.
- **By email:** send the English line and your better version to `satisfactory (at) josh.tf`.

## See also

- **[Hyperbelt](https://ficsit.app/mod/Hyperbelt)**: six tiers of belt and lift plus the Flux, up to 240,000 items a minute.
- **[Hyperpipes](https://ficsit.app/mod/Hyperpipes)**: six tiers of pipe plus the Flux, up to 60,000 m³ of fluid a minute.
- **[Hypermachines](https://ficsit.app/mod/Hypermachines)**: every production machine, extractor and generator in six tiers plus the Flux, up to 240,000 items a minute.
- **[Hyperdrones](https://github.com/josh-tf/hyperdrones)**: drone ports and drones in six tiers plus the Flux, with routes of many stops.
- **[Hypermonitors](https://github.com/josh-tf/hypermonitors)**: monitors for belts, pipes, machines, power and drone ports, and screens that list them all.
- **[Teleport Logistics](https://ficsit.app/mod/TeleportLogistics)**: send items and fluids between distant factories, and travel between your outposts.
- **[Hyperdepot](https://ficsit.app/mod/Hyperdepot)**: put items from the Dimensional Depot onto belts, and upload or restock with a key.
- **[Hyperspawner](https://ficsit.app/mod/Hyperspawner)**: item and fluid spawners and sinks, for testing.

## Credits

Satisfactory and FICSIT belong to Coffee Stain; this is an unofficial mod.
