# Model animation: layers and frame events

This page covers two things:

- **Layers:** a second animation played on top of a model's normal one.
- **Frame events:** sounds tied to animation frames, set in a small `.anim`
  text file next to the model.

Models with a skeleton (IQM, MD5, MDR and the other formats with joints) are
animated from their bones while `r_skeletalanimation` is `1` (the default).
On these, the game can play a second animation, the **layer**, and mix it in:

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

`game.set_layer(entity, frame, weight)` takes:

- `frame`: a frame number of the model (the same numbers its normal frames use);
- `weight`: 0 to 1, how much of the layer shows.

To play an animation on the layer, change the frame over time, ten frames a
second like the rest of the game (`game.after` helps). The client smooths
between frames just like it does for the normal animation.

In C game code, set the entity's `net.layer_frame` and `net.layer_weight`
(a percentage, 0 to 100) directly. They are sent to clients as net fields.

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
| `event` | Something that happens when the model reaches a frame (see below). Give it as many times as you like, up to 32. |

The `layer_joint` itself stays attached to the body and only rotates. The
joints below it blend relative to their parents. So the upper body of a
shooting animation sits correctly on the hips of a running one.

If the model has no joint with that name, the layer is off for that model.

The file is read the first time the model appears in a level. Like the model,
it can come from any pak or mod folder, so a mod can add an `.anim` file for a
model it doesn't own. After editing it, load the map again to see the change.

## Frame events

The same file can tie sounds to frames, so a model's footsteps and swooshes
stay in step with its animation without game code:

```
// models/monsters/guard/tris.anim
{
"layer_joint" "spine"
"event" "4 footstep"
"event" "10 footstep"
"event" "22 sound guard/swing.wav"
}
```

An `event` value is a frame number and what happens:

| Event | Does |
| --- | --- |
| `<frame> sound <file>` | plays the sound (a path under `sound/`) from the model |
| `<frame> footstep` | plays the step sound of the floor under the model, from its material (see MATERIALS.md), like a player's footstep; nothing with `cl_footsteps 0` |

How events fire:

- On the client, each time the model's frame changes to that frame.
- For both the normal animation and the layer.
- On every model, MD2 included, not only skeletal ones.
- Only when the model *moves to* the frame. A model that comes into view, or
  starts the level already on that frame, doesn't fire it.

To check your frame numbers, `cl_showanimevents 1` prints every event as it
fires, with the entity number and frame. A broken event line is reported in
the console when the model is first seen, and that event is skipped.

## Things to know

- With `r_skeletalanimation 0` models are drawn from their baked frames and
  layers don't show.
- A colour shell (Quad Damage, the power shield) on a skeletal model
  follows the normal animation, not the layer.
- The layer's frame and weight are kept in save games.
