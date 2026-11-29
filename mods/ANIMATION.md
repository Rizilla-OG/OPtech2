# Model animation: layers and frame events

Every model can have a small `.anim` text file next to it with frame
events (sounds on frames, below). Models with a skeleton (IQM, MD5, MDR and the other formats the engine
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
| `event` | Something that happens when the model reaches a frame (see below). Give it as many times as you like, up to 32. |

The joint at the top keeps its place on the body and only turns, and the
joints below it are blended relative to their parents, so the upper body
of a shooting animation sits on the hips of a running one. A joint name
the model doesn't have turns the layer off for that model.

The file is read the first time the model shows up in a level, from any
pack or mod folder like the model itself, so a mod can add one for a model
it doesn't own. Change it and load the map again to see the change.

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

Events fire on the client, each time the model's frame changes to that
frame, for the normal animation and for the layer's. They work on every
model, MD2 too, not only skeletal ones. A model that comes into view (or
is already standing on the frame when the level starts) doesn't fire the
frame it's on; only frames it moves to do.

`cl_showanimevents 1` prints every event as it fires, with the entity
number and frame, to check the frame numbers. A mistake in an event is
printed when the model is first seen, and the event is left out.

## Things to know

- With `r_skeletalanimation 0` models are drawn from their baked frames and
  layers don't show.
- A colour shell (Quad Damage, the power shield) on a skeletal model
  follows the normal animation, not the layer.
- The layer's frame and weight are kept in save games.
