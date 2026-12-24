# Vegetation · review 01

The owner approved all five designs at `82a0be1`. Scene metadata reflects the state at render time. Five editable Blender 4.5.17 LTS scenes based on the verified DEC-E1 sheet, SHA-256 `f78233d067a701e8fb4940bf8d280d9dd0016754c6e74c51e374cb3ba55e2c29`. Panels run from left to right. The gallery uses temporary overlays on the approved terrain, with no change to the map.

| Panel | Asset | Design |
|---|---|---|
| E1 | [Broadleaf](E1.png) | Layered sprays, exposed fork, stones and ground flowers |
| E2 | [Flowering cherry](E2.png) | Third flowering_tree design. Individual five-petal flowers on spreading branches replace the spherical masses of v02 |
| E3 | [Cypresses](E3.png) | Three heights with a low white-flowering understory, one shared sprite |
| E4 | [Willow](E4.png) | Inclined trunk, drooping shoots, narrow leaves and waterside stones |
| E5 | [Climbing plants](E5.png) | Roses and hanging wisteria on a freestanding pergola, one composite sprite |

Each PNG is a 16-sample Cycles design render at 40 px/m with a shadow catcher. JSON records the original canvas and anchor. The gallery shows a detail and a 20 px/m half-size preview. Use half the recorded anchor at that scale. Final production renders, integration and placement are separate.

Open a .blend and render with F12. To regenerate in a disposable copy with bpy 4.5.17 installed, run `python -B grow.py E2` or substitute another panel. This replaces its scene, metadata and render. The generator loads the shared TownMap/blender/lib.py or the adjacent copy in the portable archive. Check the original files with `sha256sum -c SHA256SUMS.txt` before rebuilding.
