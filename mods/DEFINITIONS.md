# Item and monster definitions

Mods can change items and monsters and add new ones with text files, no
compiler needed: pickups, ammo, how hard weapons hit, and how tough monsters
are.

## Where the file goes

Each mod folder can have one item file, named after the folder, in lower case:

```
mymod/defs/mymod.items
```

Files are read in the order the folders are stacked: `baseq2`, then each
`fs_mods` folder, then the `game` folder. If two folders define the same thing,
the later folder wins. The file can also be inside a pak (`.pak`, `.pk3`) in
that folder.

## The format

Blocks of `"key" "value"` pairs, written like map entities. `//` starts a
comment.

```
// shells boxes give 20 instead of 10
{
"classname" "ammo_shells"
"quantity" "20"
}

// a new weapon: the shotgun, but it fires bullets
{
"classname" "weapon_boomstick"
"base" "weapon_shotgun"
"pickup_name" "Boomstick"
"ammo" "Bullets"
}
```

**Changing an item:** a block whose `classname` is an existing item changes
only the fields it lists.

**Adding an item:** a new `classname` needs a `"base"`: an existing item to
copy. The new item behaves exactly like its base (how it's picked up, used and,
for a weapon, how it fires), then the fields you list replace the copy's.

- Place it in a map by its classname, like any item.
- Give it its own `pickup_name`. That's the name the HUD shows, and the name
  `give` and `use` take.

## Fields

| Field | Meaning |
| --- | --- |
| `classname` | The item's map name (`ammo_shells`, `weapon_shotgun`, ...). |
| `base` | New items only: the item to copy. |
| `pickup_name` | The name on the HUD and for `give` / `use` (`"Shells"`). Weapons find their ammo by this name. |
| `pickup_sound` | Sound played on pickup (`"misc/am_pkup.wav"`). |
| `world_model` | Model lying in the map. |
| `view_model` | Weapons: the model in the player's hand. |
| `icon` | HUD icon picture name (`"a_shells"`). |
| `count_width` | Digits shown next to the icon. |
| `quantity` | Ammo: how much a pickup gives. Weapons: ammo used per shot. |
| `ammo` | Weapons: the `pickup_name` of their ammo. |
| `gives` | Ammo: picking it up adds to this item instead (its `pickup_name`), e.g. a bigger box that gives `"Shells"`. |
| `flags` | Kinds, separated by spaces: `weapon ammo armor key powerup health stay_coop melee not_giveable instant_use tech flag`. |
| `rotate` | `1` spins the item in the map, `0` doesn't. |
| `precaches` | Extra models, sounds and pictures to load, separated by spaces. |

## Weapon numbers

Weapons can also change the numbers their firing code uses: damage, spread,
speed and so on.

- Fields you leave out keep their stock values.
- A field the weapon doesn't use is ignored (see the table below for which
  weapon uses which).
- A new weapon made with `base` fires like its base, with your numbers.

```
// a shotgun with a wide spray of weak pellets
{
"classname" "weapon_shotgun"
"pellets" "30"
"damage" "2"
"spread_h" "1000"
}
```

| Field | Meaning |
| --- | --- |
| `damage` | Damage of a hit (per pellet for shotguns; a rocket adds 0 to 19 to it). |
| `kick` | How hard a hit knocks the target back. |
| `pellets` | Shotguns: pellets per shot (the Super Shotgun splits them between its barrels). |
| `spread_h`, `spread_v` | Bullets and pellets: sideways and up-down spread. |
| `speed` | Projectiles: flight speed in units per second. |
| `radius_damage` | Rockets: the most splash damage. |
| `damage_radius` | Explosions: how far the splash reaches (for grenades, also the splash damage's reach). |
| `fire_rate` | How fast it fires, in percent of the stock pace, 10 to 400 (`200` = twice as fast). Every weapon. |

Which weapon uses which:

| Weapon | Fields |
| --- | --- |
| Blaster, HyperBlaster | `damage`, `speed` |
| Machinegun, Chaingun | `damage`, `kick`, `spread_h`, `spread_v` |
| Shotgun, Super Shotgun | `damage`, `kick`, `pellets`, `spread_h`, `spread_v` |
| Railgun | `damage`, `kick` |
| Grenade Launcher | `damage`, `speed`, `damage_radius` |
| Hand Grenades | `damage`, `damage_radius` |
| Rocket Launcher | `damage`, `speed`, `radius_damage`, `damage_radius` |
| BFG10K | `damage`, `speed`, `damage_radius` |

Quad Damage still multiplies the numbers. The mission pack weapons don't read
these fields yet, except `fire_rate`.

How `fire_rate` works: it speeds up (or slows down) the weapon's firing
animation, so everything during firing keeps in step. A Machinegun at `200`
fires 20 bullets a second instead of 10, and uses ammo twice as fast. Raising
and lowering the weapon stay at stock speed.

Limit: at a server tick rate of 10 (`sv_tickrate 10`), a weapon can't fire more
than once per server frame. So there, `fire_rate` above 100 does nothing for
weapons that already fire every frame (Machinegun, Chaingun, HyperBlaster).

Mistakes (an unknown field, a word where a number goes, a new item without
`base`) are reported in the console and skipped. The rest of the file still
loads.

## Monsters

Monsters go in a second file next to the items, `defs/<folder>.monsters`, in
the same format:

```
// a tougher soldier, in its own skin, that hits three times as hard
{
"classname" "monster_soldier_elite"
"base" "monster_soldier"
"health" "300"
"skin" "2"
"damage_percent" "300"
}
```

- A block for a stock monster (`monster_soldier`, `monster_tank`, ...) changes
  every monster of that kind.
- A block with a new `classname` and a `"base"` makes a new monster: it spawns
  as that stock monster, with your changes. Place it in maps, or spawn it from
  scripts with `game.spawn`. The base must be a stock monster.

| Field | Meaning |
| --- | --- |
| `health` | Health, replacing the stock value (and its skill scaling). |
| `gib_health` | How far below 0 health the body gibs (`-40` or `40` both mean 40 below). |
| `mass` | Weight: how far hits knock it back. |
| `skin` | Skin number of its model (stock monsters have 0 and 1 for the pain skin; some have more). |
| `scale` | Drawn size, 0.1 to 10. Only the look: the size it takes up in the world stays. |
| `damage_percent` | How hard its attacks hit, in percent (`300` = three times, `0` = none). |
| `speed_percent` | How fast it does everything, in percent, 10 to 400: walking, running, attacking, flinching (its whole animation runs faster). `200` is twice as fast. |
| `aggression` | How eager it is to attack, in percent of stock, 0 to 1000. `0` never attacks, `50` attacks half as often, `300` three times as often (up to every chance it gets). |
| `pain_delay` | Seconds it waits after flinching from a hit before it can flinch again, 0 to 60. Stock is about 3 for most monsters. `0` flinches at every hit it can, a big number makes it ignore hits while it keeps attacking. |
| `drop_height` | How far it drops off a ledge when it follows a path, 0 to 256 (`0` = never; ledges come in steps of 64). Stock: 256 for most, 192 for Gladiators, Medics, Brains and Iron Maidens, 128 for Tanks, Shamblers and Arachnids, 64 for the Supertank, 0 for bosses. A new monster drops as its base. |

A new monster keeps its base's attacks and way of moving; the fields above
only change how fast and how often. Note: the few places in stock code that
check a monster by classname see the new name, not the base's.

Things to know about the behaviour fields:

- `speed_percent` makes the animation run faster or slower, and the monster
  moves as far per frame as before, so it walks and runs faster too, and
  attacks come quicker. At a server tick rate of 10 a monster can't go faster
  than its stock pace (one animation frame per server frame).
- `aggression` changes the dice roll a monster makes when deciding whether
  to attack right now. Up close, most monsters always attack; with
  `aggression` below 100 they roll up close too.
  - The Mutant, Gekk, Arachnid and Cyborg use their own code to decide, and
    ignore `aggression`.
  - The Medic and the Parasite follow it, except for their special moves
    (healing, the Parasite's drain).
- `pain_delay` only changes how soon the next flinch can come. Whether a hit
  makes it flinch is still up to the monster's own code: some, like the Tank,
  only flinch from big hits. Nightmare skill uses 5 seconds unless
  `pain_delay` is set.

## Things to know

- Item and monster files are read once, when the game starts. Restart the
  game after changing one.
- Saves match items by classname, so a save keeps working when mods add or
  remove items. An item the game no longer has is dropped from the save, with
  a message in the console (if it was the weapon in hand, you get the Blaster).
  Very old saves, made before this feature, still need the same items they
  were saved with.
- An ammo item made with `base` has its own separate count, unless it has
  `gives`. Example: a new `ammo_shells_big` with `"gives" "Shells"` adds to
  your Shells.
- Renaming a stock item's `pickup_name` also renames it for the weapons that
  use it as ammo: change their `ammo` too.
