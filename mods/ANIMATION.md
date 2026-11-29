# Skeletal animation: layers

Models with a skeleton (IQM, MD5, MDR and the other formats the engine
loads with joints) are animated on the fly from their bones while
`r_skeletalanimation` is `1` (the default). On top of the normal animation,
the game can play a **second animation** on the same model, the layer, and
mix it in:

- over the **whole body**, as a blend between the two, or
- from **one joint down**, so the upper body plays one animation while the
  legs play another: shooting while running, waving while walking.

Classic Quake II models (MD2) have no skeleton; layers do nothing on them.

## Turning a layer on

From a script:

```lua
-- the first misc_model of the map plays frame 25 on its upper body
local model = game.find("misc_model")[1]
game.set_layer(model, 25, 1.0)

-- half and half
game.set_layer(model, 25, 0.5)

-- off
game.set_layer(model, 0, 0)
```

`game.set_layer(entity, frame, weight)` takes a frame number of the model
(the same numbers its normal frames use) and a weight from 0 to 1: how
much of the layer shows. Change the frame over time to play the layer's
animation, ten frames a second like the rest of the game (`game.after`
is handy for that). The client blends between the layer's last two frames
the same way it does for the normal animation, so it moves smoothly.

C game code sets the entity's `net.layer_frame` and `net.layer_weight`
(percent, 0 to 100) directly. They travel to clients as net fields.

## Where the upper body starts: the .anim file

Which joints the layer moves is set next to the model, in a text file with
the model's name and `.anim` for the extension:

```
models/monsters/guard/tris.iqm
models/monsters/guard/tris.anim
```

```
// models/monsters/guard/tris.anim
{
"layer_joint" "spine"
}
```

| Key | Meaning |
| --- | --- |
| `layer_joint` | The joint the layer starts at, by its name in the model. The layer moves that joint and every joint below it; the rest keep the normal animation. Without it (or without the file), the layer blends over the whole body. |

The joint at the top keeps its place on the body and only turns, and the
joints below it are blended relative to their parents, so the upper body
of a shooting animation sits on the hips of a running one. A joint name
the model doesn't have turns the layer off for that model.

The file is read the first time the model shows up in a level, from any
pack or mod folder like the model itself, so a mod can add one for a model
it doesn't own. Change it and load the map again to see the change.

## Things to know

- With `r_skeletalanimation 0` models are drawn from their baked frames and
  layers don't show.
- A colour shell (Quad Damage, the power shield) on a skeletal model
  follows the normal animation, not the layer.
- The layer's frame and weight are kept in save games.
