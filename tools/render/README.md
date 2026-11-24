# Render pipeline (Blender → assets/)

The exercise clips, league emblems, trophies, medals and the avatar are rendered in Blender with Cycles,
using Blender's Python module (`pip install bpy`). They don't need a GPU or a display. The app embeds the
results from `assets/` as Qt resources. If an image is missing, the app draws the old QPainter version of
that asset instead.

```
pip install bpy OpenEXR pillow numpy          # bpy 5.x, Python 3.13

# 1. solved exercise motion → JSON (built with the app: MOMENTUM_BUILD_TOOLS=ON)
build/momentum_rigexport rigs.json 12          # 12 rendered frames per second of loop

# 2. exercise clips (~1,800 frames, both views; resumable: finished frames are skipped)
python3 -I tools/render/render_rigs.py --rigs rigs.json --char Xbot.glb --out assets/rigs

# 3. emblems (55 + 13 plain), trophies (13), medals (4)
python3 -I tools/render/render_art.py --out assets/art

# 4. avatar: 6 poses, shading + body-part mask
python3 -I tools/render/render_avatar.py --rigs rigs.json --char Xbot.glb --out assets/art/avatar
```

Re-run CMake after rendering. The asset lists are globbed at configure time (`CONFIGURE_DEPENDS`).

## How the exercise clips are made

1. `momentum_rigexport` solves every `PoseLibrary` rig with the C99 solver, the same code the app's vector
   fallback uses. It uses `RigDims` measured on the render character, so foot anchoring and hand IK land
   on the 3D body.
2. `mombl.Poser` turns those joint positions into Mixamo bone rotations. The pelvis frame is aligned first,
   then each limb is aimed at its child joint (minimal twist from the parent). Fingers close around
   whatever is held.
3. `props.py` builds the equipment: bumper plates, bench and rack, dumbbells, pull-up and dip stations,
   cable tower, leg press, leg curl, jump rope and mat. Each frame it moves to the posed hands.
4. Each frame is rendered twice in one Cycles pass:
   - a figure pass over a transparent background, with a shadow-catcher floor,
   - 16 AOVs, one per muscle group, written as a multilayer EXR.

   The figure is composited over a studio plate rendered once per view, and saved as JPEG. The AOVs are
   reduced to a two-channel mask: grey = muscle index × 15, alpha = coverage. The app tints that mask
   live, so any custom exercise that borrows a pose highlights its own muscles.
5. `meta.json` stores the loop length and the projected 2D joints for every frame. The skeleton overlay
   and the framing (`subjectBounds`) come from it.

Views: `0` is a three-quarter angle (52° from the front) and `1` is front-on (14°).

## Character licence

The figure is Mixamo's **X Bot**, loaded from the three.js examples repository
(`examples/models/gltf/Xbot.glb`). Mixamo characters and animations are royalty-free for personal,
commercial and non-profit projects, but Adobe's terms don't allow redistributing the raw character files.
This repository ships only the rendered frames, never the `.glb`. Check Adobe's current Mixamo FAQ before
you distribute the app. To change the character, pass any Mixamo-rigged glTF with `--char`; the bone names
are the standard `mixamorig:*`.

## Fonts

`assets/fonts/` contains Inter (SIL OFL 1.1, see `Inter-LICENSE.txt`), subset to Latin and Romanian
characters with `pyftsubset`. The emblem numerals use Cardo Bold (OFL), which is only needed at render
time.
