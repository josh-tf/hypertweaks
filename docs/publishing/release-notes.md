# Hypertweaks 0.5.0

Set the time and weather from the chat, plus four new settings. Beta: keep a backup of your saves.

## New

- **Time:** type `/time` in the chat to open a small window, set the time of day and lock it there. `/time 19:30`, `/time lock` and `/time unlock` work without the window.
- **Weather:** the same window sets clear, overcast, rain or storm, and holds it until you pick Automatic. Or type `/weather clear`, `overcast`, `rain`, `storm` or `auto`.
- **Reach:** use, open and pick up things from up to five times as far away.
- **Radiation damage:** turn it down, or off.
- **Plant regrowth time:** berries, nuts, mushrooms and other plants you pick grow back sooner, down to the next day.
- **Health after dying:** come back with up to full health.

The settings are in the pause menu > **Mod Savegame Settings** > **Hypertweaks**, and do nothing until you change them.

## Good to know

- The time lock and the weather are kept in the save and apply to everyone. Any player can change them.
- While the time is locked no days pass, so plants don't grow back.
- To turn the commands off on a server, add `"Hypertweaks:time"` and `"Hypertweaks:weather"` to `disabledChatCommands` in `FactoryGame/Configs/SML.cfg`.

## Install

This version isn't on ficsit.app yet. To get it now, download the zip for your platform (`Hypertweaks-0.5.0-Windows.zip`, `-WindowsServer.zip` or `-LinuxServer.zip`) and extract it into `FactoryGame/Mods/Hypertweaks`, replacing the old version. `Hypertweaks-0.5.0.zip` holds all three, for mod managers.

Built for Satisfactory 1.2.6 with SML 3.12.1. Use the same mod version on the server and every client. Clients follow the host's settings.
