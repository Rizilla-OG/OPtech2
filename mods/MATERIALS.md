# Surface materials

A material is what a surface is made of: metal, wood, glass, carpet. The
engine gives every surface in a map a material, so the game can make it
sound and act like what it is.

Today materials only choose footstep sounds. Later milestones will add impact
effects, physics, and the textures used for lighting.

## Where the files go

```
baseq2/defs/baseq2.materials      shipped with the game
mymod/defs/mymod.materials        a mod's own
```

Every folder in the mod stack can have one, named after the folder. They're
read lowest first: `baseq2`, then the `fs_mods` folders in order, then the
`game` folder. They're re-read every time a map loads: edit the file, type
`map <name>` again, and the change shows.

## The format

Blocks of `"key" "value"` pairs, written like map entities. `//` starts a
comment.

```
// mymod/defs/mymod.materials
{
"name" "metal"
"footsteps" "mymod/steps/metal"
"textures" "e1u1/metal* e1u1/floor1_* e2u3/grate?"
}
```

| Key | Meaning |
|---|---|
| `name` | the material's name, up to 15 letters. Required. |
| `footsteps` | where its step sounds are, as a path under `sound/` without the number: `mymod/steps/metal` uses `sound/mymod/steps/metal1.wav`, `metal2.wav` ... up to 8, the ones that exist. Without it: `player/steps/<name>`. |
| `textures` | the textures made of it, separated by spaces. `*` matches any letters, `?` one letter. Texture names are the ones maps use, without `textures/` or an extension (`e1u1/metal3_5`). Not case sensitive. |

- A block whose `name` is already used **changes** that material: a mod can
  give the stock `wood` its own steps without repeating anything else.
- A new `name` **adds** a material.
- A mistake (no name, an unknown key, a name that's too long, a missing
  brace) is reported with the file and line, and that block is skipped.

## Which material a texture gets

1. The **last** block, in reading order, whose `textures` pattern matches the
   texture's name. So a mod above `baseq2` wins, and within one file a later
   block wins.
2. Otherwise the re-release's `textures/<texture>.mat` file, if the data has
   one. The re-release ships one for almost every texture (3909 of them,
   naming 15 materials).
3. Otherwise none. A surface without a material makes the stock footstep
   sounds.

On the classic (1997) data there are no `.mat` files and no per-material
step sounds, so surfaces have no material until a materials file names one.

## The shipped materials

`baseq2.materials` lists the re-release's materials with the step sounds it
ships in `sound/player/steps/` (re-release data only):

`boot`, `carpet`, `clank`, `energy`, `flesh`, `glass`, `grass`, `junk`,
`ladder`, `meat`, `mech`, `snow`, `splash`, `step`, `tile`, `wood`.

`ladder` is used while climbing a ladder, whatever the surface says.

## Trying it out

| Command | Does |
|---|---|
| `materials` | lists every material: its footsteps, how many texture patterns name it, and the file that last defined it |
| `material` | names the texture and material of the surface in front of you |

## For programmers

The engine side is `src/common/materials.c`. The map loader calls
`Mat_TextureMaterial` for every texture and stores the answer in the
surface (`csurface_t` `material`, 16 bytes), which the game sees in every
trace (`trace.surface->material`). Step sounds come from
`Mat_FootstepPrefix`, through the effects extension's `FootstepSfx` in the
game library.
