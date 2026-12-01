# Effect shaders and your own effects

OpenTech2 draws effect shaders on models: a game picks one per entity with the `fx` net field (and its colour
with `fx_color`). The built-in looks are:

| Number | Look |
|---|---|
| 1 | frozen: ice blue, frosted edges, a few glints |
| 2 | burning: charred, flame bands crawling up, a bright rim |
| 3 | shock: thin arcs crawling over it, flickering |
| 4 | dissolve: eaten away by noise as the amount rises, with a glowing edge |
| 5 | hologram: see-through, one colour, scanlines running up |
| 6 | ghost: see-through, pale, glowing at the edges |
| 7 | glow: a soft pulsing light at the edges |
| 8 | shield: a bubble of glowing hex cells floating off the body |
| 9 | shield break: the bubble coming apart cell by cell |
| 10 | paint: recoloured by brightness, keeping the texture's detail |

The `fx` field packs the effect in bits 0-7, its strength (0-255) in bits 8-15 and "seen through walls" in bit 16.
The wiki's Net Fields page has the details.

## Your own effects: `effects.txt`

A mod adds effects of its own, numbers 32 to 255, in `effects.txt` in its folder. Each one is a built-in look
with its own colour and tuning, a line each:

```
// number  name         look      red green blue  speed  size  rim  see_through
32         plasma_burn  burning   0.3 0.6 1.0     2.5    0.5   1.5  0
33         toxic_ghost  ghost     0.4 1.0 0.2     1      1     2    0.8
34         big_ice      frozen    0.9 0.6 1.0     1      3     0.5  0
35         slow_shock   shock     1.0 0.3 0.9     0.3    2     1    0
```

| Column | What it does |
|---|---|
| number | what the game sends in `fx` (bits 0-7), 32 to 255 |
| name | for you (and messages); one word |
| look | `frozen`, `burning`, `shock`, `dissolve`, `hologram`, `ghost`, `glow`, `shield`, `shield_break` or `paint` (or its number) |
| red green blue | the colour, 0 to 1, used when the game sends no `fx_color` |
| speed | how fast it moves: 2 twice as fast, 0.5 half; 1 (or 0, or left out) as built |
| size | how big its pattern is (flames, frost, arcs, hex cells): 3 three times bigger |
| rim | how strong the glow at the edges is |
| see_through | 0 to 1: how much of the model shows through at full strength; 0 keeps the look's own (hologram and ghost are see-through already) |

The last four can be left out. The game sends the number with a strength as for a built-in look:
`ent->net.fx = 32 | (255 << 8)` in our game's code is plasma_burn at full strength. In our game library,
`g_fx_test 32` puts it on every live monster to try it.

The file is read the first time one of its effects shows, and again when the game folder changes. A line that
doesn't read (a missing column, an unknown look, a number outside 32-255) is printed in the console and left out.

Works on Vulkan and OpenGL 3. On the Kex engine nothing reads `effects.txt` or the `fx` field.

![Built-in looks (top) and the recipes above built on them (bottom)](../docs/screenshots/m3_model_fx_recipes.png)
