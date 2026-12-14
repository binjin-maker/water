# FLOODLINE

A tower defense game where the enemy is a real flood. Hundreds of thousands of simulated drops pour downhill toward your camp, piling up, finding gaps and eating the riverbanks as they go. Burn it, shoot it, zap it, blow it back, and hope the ground holds.

![icon](res/icon48.png)

## Download

**[FloodlineTD.ex_](https://github.com/binjin-maker/water/raw/main/FloodlineTD.ex_)** (Windows 10/11, 64-bit)

Rename `FloodlineTD.ex_` to `FloodlineTD.exe` after downloading, then run it. It checks this repo on launch and updates itself automatically.

**Mac** (macOS 11 or newer, Apple Silicon and Intel)

Open Terminal (press Cmd+Space, type Terminal, press Return), paste this and press Return:

```
curl -fsSL https://raw.githubusercontent.com/binjin-maker/water/main/install_mac.sh | bash
```

It puts Floodline in your Applications folder and opens it, with no security warning. From then on it updates itself like the Windows version. Run the same command again any time to reinstall, including over a copy macOS refused to open.

Why Terminal: macOS warns that it "could not verify" any app that isn't registered with Apple, which costs $99 a year. Files downloaded from Terminal don't get flagged, so the warning never comes up. [install_mac.sh](install_mac.sh) is short if you want to read it first.

Rather download it yourself? Get **[FloodlineMac.zip](https://github.com/binjin-maker/water/raw/main/FloodlineMac.zip)**, unzip it, drag Floodline into Applications and open it. On macOS 15 and newer, click **Done** on the warning, then go to System Settings > Privacy & Security, scroll down and click **Open Anyway**. On macOS 14 and older, right-click the app and choose **Open**, then **Open** again. Keep it in Applications so it can update itself.

## The game

- **The flood is a physics sim.** Every speck of blue is a drop with its own HP. Water flows downhill, pools behind obstacles, overflows banks and spills through any gap.
- **Oversplash.** Water forced through a narrow channel or slamming into a bend splashes up over the bank, soaking the ground and knocking turrets, walls and banks a little.
- **Erosion.** Water eats the banks. Channels widen, islands shrink, and a turret on a crumbling bank falls in. Turrets the flood swallows drown.
- **Lava** is slow but brutal: it eats through banks far faster than water, hits your camp four times as hard and melts turrets and walls fast.
- **9 turrets, 2 builds each:** Repeater, Scorcher, Arc Coil, Lance, Gust, Howitzer, Singularity, Cryogen, Seeder. Their models change as you upgrade them: armor plating, heat sinks, antennas, hotter weapons and gold trim at mastery.
- **Base turret:** a skill tree unlock (1 seal, branching off CAMP) that builds a wooden watchtower with a small repeater gun on your camp wall. It's part of the camp, so it can't be hit, moved or removed, and it shoots whatever gets close to home. Upgrade it like any turret (damage, fire rate, range, splash, pierce, reload, mastery). WATCHTOWER adds a second and a third tower.
- **Cryogen** sprays a cone of frost like a flamethrower. Water it hits freezes into ice that blocks and redirects the flood, then melts (about half the water comes back), and water it can't freeze yet gets chilled and slowed. Lava can't freeze, so the frost cools it down and kills it instead. Flame that touches the ice flashes it straight to steam. Bullets and beams fly over the ice.
- **Seeder** fires a shotgun blast of seeds. Water they hit turns green and slow, and if it survives long enough it sprouts into patches of grass right in the riverbed. Green water that reaches your camp still hurts. Seeds don't work on lava, so Seeders sit out lava levels. FERTILIZER in the skill tree makes it grow faster.
- **Targeting.** Turrets start out on manual aim: place one, then click where it should shoot. Guns and sprayers cover a cone in that direction, the Arc Coil and Howitzer cover a circle around the spot you picked. AUTO AIM, a cheap upgrade right next to the start of the skill tree, lets turrets aim themselves: FRONT (water closest to your camp), LAST (water furthest back) or DEEPEST (wherever the most water is). Switch per turret from its panel, press T to cycle or A to re-aim by hand. New turrets of a type use the last mode you picked for it.
- **Camp HP is the same on every level** (more only from upgrades; levels with two camps get twice as much), so late levels don't hand you a huge cushion.
- **Reloads.** The Repeater, Lance and Howitzer fire in bursts, then reload (the little yellow bar). QUICK RELOAD in the skill tree and field upgrades speed it up. Idle guns top up between surges.
- **On Field Upgrades:** a skill tree unlock that turns the damage you deal to water into a currency. Select a turret and press U to buy its 5 temporary levels one at a time. Each level adds damage, fire rate, HP and reload speed, and visibly rebuilds the turret in its own colors: steel trim, plated legs, armor pods, heavy legs and fins, then gold trim and a crest at level 5.
- **Turret previews:** hover a turret card (or any turret node in the skill tree) to see its live stats with your upgrade bonuses, plus the real turret with your upgrades defending a tiny map against real water. Each turret gets a scene built for it: the Lance fires down a long lava canal, the Cryogen chokes a funnel in the snow, the Scorcher burns a tight river bend in a meadow, the Gust holds a river back, the Void sits on a confluence, the base turret guards its camp, and so on.
- **Howitzer** is a fixed gun emplacement. It turns slowly toward its target, raises its barrel, fires, and lowers it again once the river is clear. TRAVERSE in the skill tree makes it turn faster. Shells go off in a proper fireball with a shockwave and debris. INCENDIARY in the skill tree leaves the blast zone burning.
- **Geysers** mark where the flood comes from. They bubble before the level starts, spit and shake during the level, rumble before each surge and erupt while it pours. When the flood covers them, the rocks sink and only the water shows.
- **4 abilities:** Meteor, Ice Dam, Skybolt, Backwash.
- **Bank reinforcement:** stone-line a riverbank so it barely erodes. It protects turret ground but can't block the flood.
- **Wood walls:** unlocked with CARPENTRY in the skill tree. They block and steer water, but they're weak and the flood breaks them.
- **229 upgrades** in a skill tree, paid in three currencies: Scrap (every drop destroyed), Seals (first clears and endless milestones) and Stars (perfect clears, endless milestones and lifetime milestones). Mastery nodes never cap.
- **24 levels**, each with a Challenge and a Horde mode (Horde is 2.5x the drops at full strength): Meadow Creek, Twin Forks, Hex Isles, Canyon Run, Sandbar Delta, Old Dam, The Mire, Magma Vent (lava), Spiral Basin, Glacier Melt (two camps, the ice melts into more water), Archipelago, The Deluge, Switchbacks, Oxbow Bend, Dune Sea, Frozen Falls, Caldera (lava), The Floodgate, Confluence (two rivers merge into one huge one), The Canals (a grid of stone canals with cracks in them), Mudflats (braided channels in soft mud), Permafrost (three glaciers and a melting ice sheet), Obsidian Flats (two lava vents) and the final boss, The Nile: five geysers filling a huge reservoir behind a dirt dam, with your camp on the other side.
- **Late levels are mostly water.** From Switchbacks on, the geysers sit in open water with a no-build ring around them (it shows in red while you place a turret), channels are wider and the land breaks up into islands, so you can't just wall off the geyser.
- **Prepare phase:** you get up to 1:30 to build before the flood starts on its own. Abilities only start charging once the flood does.
- **Endless mode** (page 3 of PLAY): 8 maps where the surges never stop. Each surge is bigger and tougher than the last, every surge you survive pays scrap (more each time), and the camp patches up a little in between. Survive 10 and 20 surges on a map for a seal each, 30 for a star. End the run from the menu any time to cash out. Each map unlocks when you clear its level on Normal.
- **Endless maps with dams:** The Locks, The Fingers, Sandbag Delta and Ice Dams are built for endless. Stone dams, sandbag dikes and ice walls hold the flood to a long route, then crack and give way one by one as the run goes on, and each break opens a shorter path to your camp. Hover a dam to see how much it has left and which surge it should fail around. Ice dams dump their meltwater when they go.
- **Title screen bot:** behind the menu a bot plays endless on a rotating map. It starts with three turrets and keeps building as the surges roll in, buying field upgrades and firing abilities, and usually holds out for 30-40 surges before the next map fades in.
- **3 save slots:** SAVES on the title screen. Each save keeps its own levels, upgrades, currencies, records and play time. Load one, start a new game in an empty slot, or wipe a slot to start over. Settings are shared.

## Controls

| Key | Action |
| --- | --- |
| 1-9 | Pick a turret (press again to switch build) |
| Left click | Place / aim / select |
| F | Reinforce a bank (click start, click end) |
| G | Wood wall (click start, click end) - unlock CARPENTRY first |
| Z | Remove a barricade / pick up a wood wall |
| Q W E R | Abilities |
| Space | Start the flood / pause |
| Tab | Game speed x1/x2/x3 |
| Mouse wheel | Zoom (x1-x3) |
| Right-drag / arrows | Pan |
| Right click / Esc | Cancel |
| M / X | Move / remove the selected turret |
| A | Aim the selected turret by hand |
| T | Cycle the selected turret's targeting (needs AUTO AIM) |
| U | Field upgrade the selected turret (needs ON FIELD UPGRADES) |
| F11 | Fullscreen |

## Building

`./build.sh win` cross-compiles the Windows exe with zig (`pip install ziglang`), `./build.sh linux` builds a Linux binary. `./build_mac.sh` builds the universal Mac app on a Mac; GitHub Actions runs it on every push and commits `FloodlineMac.zip`, `FloodlineMac.bin` (what the Mac updater downloads) and `macversion.txt`. Pure C + raylib 5.5.

Saves live in `%APPDATA%\Floodline\` on Windows and `~/.floodline/` on Mac and Linux (`save1.txt` to `save3.txt`, plus `settings.txt`). An old `save.txt` becomes save 1 automatically.

## Music

Music by [Komiku](https://freemusicarchive.org/music/Komiku/), released under CC0 1.0: tracks from *Helice Awesome Dance Adventure !!* (menu; the chill/fight versions of Road 1, Road 3, Road 4 and Cliff Road, which crossfade as the flood surges) and the win/lose jingles from *Incredible Kart Game*. Four more Komiku tracks sit unused in `res/music` for later.
