# D4 · Bridge approaches, approved design 02

The owner approved the revised approaches and water under the arches on 2026-12-25 at a679bfb.
Open D4.blend in Blender 4.5.17 LTS for the complete review scene. All objects are local. Most.png shows the game projection at 20 px/m. Nabrezi.png and Breh.png use lower inspection angles. These are 16-sample previews.

The terrain copy omits Span and eight Bridge deck meshes. Three original D4 modules sit at the river level of −0.35 m. Two 26 m approaches follow the street centre at Y 27. The west approach leaves a four-metre opening over the paved quay. Geometry checks sample all nine openings, the passage and both transitions. No collision or navigation changes are included.

Run build.py using bpy 4.5.17 from the repository to recreate the scene and views, then verify.py to regenerate validation.json. Input hashes are in layout.json. Keep the existing approved terrain archive intact. For future map assembly use the crossing scene in place of the old flat span and avoid adding a second D4 overlay. The game map is unchanged.
