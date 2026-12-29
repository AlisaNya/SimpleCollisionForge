<p align="right">
  <a href="README.ru.md"><img alt="Русский" src="https://img.shields.io/badge/%D0%AF%D0%B7%D1%8B%D0%BA-%D0%A0%D1%83%D1%81%D1%81%D0%BA%D0%B8%D0%B9-blue?style=for-the-badge"></a>
  <img alt="English" src="https://img.shields.io/badge/Language-English-brightgreen?style=for-the-badge">
</p>

# Simple Collision Forge

**An Unreal Engine editor plugin that builds lightweight simplified collision for a Static Mesh: thin boxes laid on the mesh's own planes. It sits between the engine's "simple" and "complex" collision.**

[![License: FAB](https://img.shields.io/badge/License-FAB-orange.svg)](LICENSE)
![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.6%20%E2%80%93%205.9-black)
![Type](https://img.shields.io/badge/module-Editor%20only-informational)

---

## Table of contents

1. [Why this exists](#why-this-exists)
2. [Features](#features)
3. [Status and compatibility](#status-and-compatibility)
4. [Installation](#installation)
5. [Quick start](#quick-start)
6. [Workflows](#workflows)
   - [A. Automatic (one button)](#a-automatic-one-button)
   - [B. Vertex markers](#b-vertex-markers)
   - [C. Viewport pick mode](#c-viewport-pick-mode-experimental)
7. [Settings reference](#settings-reference)
8. [How it works](#how-it-works)
9. [Output and naming](#output-and-naming)
10. [Limitations](#limitations)
11. [Troubleshooting](#troubleshooting)
12. [Testing the geometry core](#testing-the-geometry-core)
13. [Project layout](#project-layout)
14. [Contributing](#contributing)
15. [License](#license)

---

## Why this exists

Unreal's Static Mesh editor gives you two extremes:

| | Simple collision | Complex collision |
|---|---|---|
| What it is | One box / sphere / capsule / convex hull for the whole mesh | Every render triangle |
| Cost | Very cheap | Expensive physics cooking and queries |
| Problem | A hollow shape (a room, a crate, a corridor) becomes a solid block, so the character cannot enter | Accurate, but heavy |

The usual middle ground is to open Blender and hand-build a second, simplified mesh on top of the first. This plugin does that step inside the editor.

**Idea:** most architectural and prop meshes are made of flat faces. Find those planes, replace each one with a thin box, and leave the openings free.

For a 400 × 400 × 300 cm room with a 100 × 200 cm doorway, the result is 8 boxes. The wall with the door becomes three boxes around the opening, so the doorway stays walkable.

## Features

- **Automatic mode.** One click detects the planes of the mesh and writes box collision.
- **Opening-aware.** A plane with holes (a door, a window) is split into several boxes around the hole instead of one box covering it.
- **Vertex markers.** Place markers, snap them to mesh vertices, and build either one box through them or whole planes under them.
- **Viewport pick mode** *(experimental)*. Click vertices and planes directly in the level viewport. A live preview shows what Auto would build, and you can exclude planes you do not want.
- **Presets** (Rough, Balanced, Precise) plus fully tunable thresholds.
- **Non-destructive.** Generated boxes are named `SCF_*`, so re-running replaces only what the tool made. Every operation is one undo step.
- **Pure editor module.** Nothing from this plugin ships in a packaged game.
- **Geometry core is engine-independent** and has a standalone test (see [Testing](#testing-the-geometry-core)).

## Status and compatibility

| Item | State |
|---|---|
| Unreal Engine | Developed and built against **5.7**. Intended for 5.6 to 5.9. |
| Automatic mode | Verified in the editor on 5.7 (box test mesh). |
| Vertex markers | Verified in the editor on 5.7. |
| Viewport pick mode | **Experimental.** Written against the 5.7 editor-mode API; it may need small signature adjustments in other versions. |
| Geometry core | Covered by a standalone test (`Tests/run_core_test.sh`). |

The plugin is an **Editor** module. It has no runtime code.

If the pick mode does not compile on your engine version, it is isolated and can be removed without affecting the rest. See [Troubleshooting](#troubleshooting).

## Installation

1. Copy the `SimpleCollisionForge` folder into your project's `Plugins/` directory:

   ```
   <YourProject>/Plugins/SimpleCollisionForge/
   ```

2. Right-click your `.uproject` → **Generate Visual Studio project files**.
3. Build the **Development Editor** configuration.
4. Open the editor. If the plugin is not enabled, enable it under **Edit → Plugins → Editor → Simple Collision Forge** and restart.

C++ projects only, since the plugin is distributed as source. A Blueprint-only project can be converted by adding any C++ class.

## Quick start

1. In the Content Browser, right-click a Static Mesh → **Simple Collision Forge: Open tool**.
2. Pick a **Preset** (start with *Balanced*).
3. Press **Generate**.
4. In the Static Mesh editor, enable **Show → Simple Collision** to inspect the boxes.

Shortcut: right-click one or several meshes → **Simple Collision Forge: Generate (current settings)** runs the automatic mode on all of them without opening the window.

The tool is also available from **Tools → Simple Collision Forge...** in the level editor and from a **Simple Collision Forge** button on the Static Mesh editor toolbar (the toolbar button depends on the engine's menu name and may be absent in some versions; the other entry points always work).

## Workflows

### A. Automatic (one button)

`Target Mesh` → **Generate**.

What happens:

1. The mesh's vertices are welded (render data is split along UV seams and hard edges).
2. Triangles are grouped into planes.
3. Separate patches lying in the same plane are merged (for example a floor cut by seams).
4. Each plane is fitted with a minimum-area oriented rectangle.
5. If a plane is not nearly full (see `Single Box Fill Ratio`), it is rasterised and decomposed into the largest filled rectangles, so holes stay open.
6. Each rectangle becomes a thin Box of the configured `Thickness`.

**Remove generated** deletes only the `SCF_*` boxes and leaves everything else untouched.

### B. Vertex markers

For when you want to control exactly which surfaces become collision. Needs the mesh placed in the level.

1. Select the Static Mesh actor in the level.
2. **Spawn marker**, repeated as needed. Each new marker appears at the next corner of the mesh's bounding box.
3. Move markers near the corners you care about, or hold **V** while dragging for the editor's vertex snapping. **Snap to vertices** then moves each marker to the nearest mesh vertex.
4. Choose one:
   - **Box from markers**: three or more markers produce **one** box fitted to their plane (four vertices give a rectangle).
   - **Planes from markers**: a marker placed on or near a face selects the whole coplanar surface under it; holes are respected.

Notes:

- If only markers are selected, the tool remembers the mesh actor selected last. If no markers are selected, all markers in the level are used.
- Markers are transient. They are never saved into the level.
- With `Consume Markers` on, markers are deleted after a successful operation.

### C. Viewport pick mode (experimental)

Select a Static Mesh actor in the level, then press **Pick in viewport (toggle mode)** in the tool window.

The viewport immediately shows a **preview**: an outline of every rectangle that Auto would turn into a box. For a wall with a door you see the several rectangles around the doorway. Outline colours: one hue per plane, **red** = excluded, **cyan** = picked.

| Action | Input |
|---|---|
| Pick a vertex (yellow highlight under the cursor) | LMB |
| Pick / unpick a whole plane | Shift + LMB |
| Exclude / include a plane from the automatic set | Ctrl + LMB |
| Create boxes from picked vertices (3+) and picked planes | Enter |
| Create boxes for **all** previewed planes except excluded ones | A |
| Undo last pick | Backspace |
| Clear picks | C |
| Toggle preview | P |
| Re-analyse after changing settings | R |
| Leave the mode | Esc |

Alt-orbit and RMB-fly navigation are not affected. Perspective viewports only.

## Settings reference

Values apply to the Auto mode and, where noted, to markers.

### Target

| Setting | Default | Meaning |
|---|---|---|
| Preset | Balanced | Overwrites the detection and box values below. Editing a value afterwards is fine. |
| Target Mesh | – | Mesh the buttons in the tool window act on. |
| LOD Match Tolerance | 3 cm | (Source LOD = -1 only) How far another LOD's surface may be from a plane and still count as the same plane. |
| LOD Min Coverage | 0.6 | (Source LOD = -1 only) Fraction of a plane that must be found in **each** other LOD. |
| Source LOD | -1 | **-1 = planes common to all LODs of the mesh** (a plane is built only if every LOD confirms it, see [LODs](#lods)). **0, 1, 2…** = analyse exactly that LOD. Editor-generated LODs without source data are read from the built render data. |

### Plane detection

| Setting | Default | Meaning |
|---|---|---|
| Angle Tolerance | 3° | Max deviation between a triangle's normal and the plane's normal. |
| Plane Tolerance | 1 cm | Max distance of a vertex from the plane. Raise for slightly wavy walls. |
| Min Plane Area | 400 cm² | Smaller planes are ignored (trim, bolts, small details). |
| Merge Coplanar Patches | on | Merges separate patches that lie in the same plane. |
| Skip Down Facing Planes | off | Ignores planes whose normal points down. |

### Boxes

| Setting | Default | Meaning |
|---|---|---|
| Thickness | 10 cm | Thickness of each generated box. |
| Thickness Mode | Behind surface | Behind = into the solid, Centered = straddling the face, In front = outward. |
| Single Box Fill Ratio | 0.92 | A plane filled at least this much gets one box. Below it, the plane is split around holes. |
| Min Opening Size | 8 cm | Raster cell used to find holes. Openings narrower than this are ignored. |
| Min Box Size | 8 cm | Boxes narrower than this are dropped. |
| Max Boxes Per Plane | 12 | Cap on boxes a single plane can produce. |
| Max Planes | 64 | Only the largest N planes are used. |
| Shape Mode | Volumetric triangles | **Boxes only**: rectangles, for simple shapes. **Volumetric triangles** (default): the plane is cut into convex pieces along its own triangles, each piece into triangles, and every triangle becomes a thin slab; a piece that is a rectangle (e.g. two triangles) becomes ONE box. **Convex pieces**: like triangles, but a piece stays one convex slab (trapezoid, half-arch). Holes (doors, windows) stay open in every mode. The mode is your choice, it does not depend on how exact the plane is. |
| Merge Triangles To Boxes | on | Triangles mode: rectangular pieces become one box instead of triangles. |
| Max Shapes Per Plane | 32 | Triangles / Convex modes: the largest N shapes of a plane are kept. |
| Split Large Shapes / Max Shape Size | off / 300 cm | Shapes with a side longer than this are split into smaller ones (helps against fast objects passing through). Small shapes are dropped by `Min Plane Area` / `Min Box Size`. |
| Max Hull Vertices | 8 | A round or many-cornered piece is simplified to at most this many corners. |
| Max Total Boxes | 256 | Hard cap for one run. |

### Output

| Setting | Default | Meaning |
|---|---|---|
| Clean Mode | Replace boxes made by this tool | *Keep existing*, *Replace boxes made by this tool*, or *Clear ALL simple collision first*. |
| Use Simple as Complex | off | Also sets Collision Complexity to "Use Simple Collision As Complex" so traces hit the boxes too. |

### Markers

| Setting | Default | Meaning |
|---|---|---|
| Marker Thickness Mode | Centered | For *Box from markers*. The surface direction is unknown, so Centered is the safe choice. |
| Marker Snap Radius | 0 (no limit) | Snap only to vertices closer than this (world cm). |
| Marker Plane Search Radius | 30 cm | *Planes from markers* picks the face nearest to a marker within this distance. |
| Marker Scale | 0.2 | Size of the marker sphere. |
| Consume Markers | on | Delete markers after use. |

### Presets

| | Rough | Balanced | Precise |
|---|---|---|---|
| Angle Tolerance | 8° | 3° | 1.5° |
| Plane Tolerance | 2 cm | 1 cm | 0.3 cm |
| Min Plane Area | 2500 cm² | 400 cm² | 50 cm² |
| Single Box Fill Ratio | 0.85 | 0.92 | 0.97 |
| Min Opening Size | 20 cm | 8 cm | 3 cm |
| Min Box Size | 20 cm | 8 cm | 3 cm |
| Max Boxes Per Plane | 6 | 12 | 24 |

## How it works

The geometry lives in `Private/Core/SCFCore.*` and depends only on `CoreMinimal`.

1. **Weld.** Vertex positions are quantised and sorted so that duplicated render vertices share one id.
2. **Adjacency.** Triangles sharing a welded edge become neighbours.
3. **Region growing.** Starting from the largest triangle, neighbours are added while their normal stays within `Angle Tolerance` of the *seed* normal and all their vertices stay within `Plane Tolerance` of the *seed plane*. Comparing against the seed rather than the previous triangle prevents drift along gently curved surfaces.
4. **Merge.** Clusters with the same normal and plane offset are merged, even if they are not connected.
5. **Rectangle fit.** The cluster's vertices are projected into the plane, the convex hull is built, and the minimum-area bounding rectangle is found by testing each hull edge as an axis.
6. **Hole handling.** The plane is rasterised in the rectangle's own frame. If the filled fraction is below `Single Box Fill Ratio`, the largest all-filled rectangle is extracted repeatedly (histogram and stack method) until nothing significant remains.
7. **Boxes.** Each rectangle plus `Thickness` becomes an `FKBoxElem`, oriented by the plane's frame and offset according to `Thickness Mode`.

Triangle winding: Unreal's front faces are clockwise, so indices are swapped on import to give outward-pointing normals. "Behind" therefore always means "into the solid".

## Output and naming

Boxes are written to the mesh's `UBodySetup` and named:

| Prefix | Produced by |
|---|---|
| `SCF_Auto_N` | Automatic mode, pick-mode *A* |
| `SCF_Plane_N` | Planes from markers, picked planes |
| `SCF_Marker_N` | Box from markers, picked vertices |

`Remove generated` and `Clean Mode = Replace` act on everything starting with `SCF_`. Boxes you add by hand are never touched in those modes.

Every operation is wrapped in an editor transaction (**Ctrl+Z** works).

## Preview viewport

The tool window has its own 3D preview on the left (reachable from the Static Mesh Editor toolbar button as before). It shows the Target Mesh and draws, as lines and points (no actors, no meshes), what the current settings would build:

- coloured outlines = planned boxes and triangles / convex slabs per plane, red = excluded planes;
- **click** a vertex = marker (orange); 3 or more markers give one box (shown in magenta before you create it);
- **Shift + click** picks a whole plane, **Ctrl + click** excludes or includes a planned plane;
- drag = orbit the camera, mouse wheel = zoom, RMB / Alt as in any viewport;
- buttons above the preview (and the keys Enter, A, Backspace, C, P, R): *Create picked*, *Create all*, *Undo*, *Clear*, *Preview on/off*, *Refresh*, *Show collision*, *Focus*.

The preview follows the `Target Mesh` setting and is re-analysed when you change a setting. After using the buttons on the right (Generate, Remove...), press *Refresh* and *Show collision* to see the result.

## LODs

### One mesh with several LODs

Unreal keeps **one** physics setup per Static Mesh. The LODs inside a mesh are only reduced render versions, and the engine does not switch collision by LOD. The plugin therefore writes one set of boxes per mesh, and `Source LOD` decides what is analysed:

- `Source LOD = -1` (default): **planes common to all LODs.** The mesh is analysed (using its *LOD For Collision*, clamped to the existing LODs), then for every plane the plugin samples its surface and checks that each other LOD has a surface with a similar normal within `LOD Match Tolerance`. A plane found in less than `LOD Min Coverage` of any LOD is **not built**. This suits trees, props with optional parts and automatically reduced LODs. The log lists each rejected plane and the LOD that disagrees. In viewport pick mode the rejected planes start excluded (red); bring them back with Ctrl + LMB.
- `Source LOD = 0, 1, 2…`: exactly that LOD, no comparison.
- LODs made by the editor's reduction have no source mesh description; their triangles are read from the built render data.

The log line `analysing LOD N` (filter `LogSCF`) says which LOD was used.

### Separate meshes per LOD

If LODs are separate Static Mesh assets, each has its own collision and the engine already chooses the LOD and its mesh. Use the **LOD chain / batch** section of the tool window:

1. **Find LODs by name.** For the Target Mesh the plugin looks in the same folder for `Name_LOD0`, `Name_LOD1`… (the suffix is case-insensitive). The meshes are written into the `LOD Meshes` array (index = LOD number). A mesh without a suffix counts as LOD0 when no `_LOD0` exists. Nothing found: the Target Mesh alone is used. You can also fill or edit `LOD Meshes` by hand.
2. **Generate for LOD chain.** Every distinct mesh in `LOD Meshes` is analysed separately and gets its own boxes (with the current settings). If `LOD Meshes` is empty it is filled by name first.

### Folders and selections

Set `Batch Folder` and press **Run on folder**, or select folders and/or meshes in the Content Browser and press **Run on Content Browser selection**. `Batch Mode` decides what that means:

| Batch Mode | Effect |
|---|---|
| Process every mesh separately | Each static mesh in the folder (not subfolders) or selection gets its own collision. Names do not matter. |
| Folder = LOD chain, assign to LOD slots | The meshes of the folder are ordered by triangle count (most detailed = LOD0) and written into `LOD Meshes`; names are not touched. Then each gets collision. |
| Folder = LOD chain, rename to Name_LODn | Same ordering, plus renaming to `<name of the most detailed mesh>_LOD0`, `_LOD1`… The rename list is shown for confirmation first and uses the editor's rename, so references are kept. Cancelled if a target name already exists. |

Meshes selected individually (not as a folder) are always processed separately. Ordering by triangle count assumes that detail only decreases from LOD to LOD, which holds for normal LOD chains.

## Limitations

- Shapes are boxes and convex prisms (a plane outline extruded by `Thickness`). There are no spheres or capsules. Prisms are made only for planes that are convex enough; a plane with holes or a concave outline is split into boxes.
- A curved outline (arch) becomes a prism with at most `Max Hull Vertices` corners, so it is a faceted approximation. Curved *surfaces* (cylinders, domes) still turn into many small planes. Use the *Rough* preset, raise `Min Plane Area`, lower `Max Planes`, or exclude planes in pick mode. For such parts the standard convex collision is usually the better tool.
- Openings smaller than `Min Opening Size` are ignored. The raster is at most 96 × 96 cells per plane.
- The mesh needs an editable source (a mesh description for the chosen LOD).
- The decomposition is greedy, so very irregular holes may produce a few more boxes than the theoretical minimum.
- Pick mode works in perspective viewports only.

## Troubleshooting

**Nothing happens when I press a button.**
Open **Window → Developer Tools → Output Log** and filter by `LogSCF`. Every click and every result is logged, including the number of vertices, planes and boxes.

**Boxes appear but on the wrong side of the surface.**
Change `Thickness Mode`. For meshes imported with flipped faces "Behind" and "In front" swap.

**"has no editable mesh description for LOD N".**
The mesh has no source data for that LOD. Change `Source LOD`, or re-import the mesh.

**"No planes passed the filters".**
Lower `Min Plane Area` / `Min Box Size`, raise `Angle Tolerance` / `Plane Tolerance`, or pick the *Precise* preset.

**Snap to vertices says "0 of N".**
`Marker Snap Radius` is smaller than the distance to the nearest vertex. Set it to `0` (no limit).

**Pick mode does not compile on my engine version.**
It is isolated. Delete `SCFPickMode.h`, `SCFPickMode.cpp`, and the lines tagged `// SCF_PICKMODE` in `SimpleCollisionForgeModule.cpp`. Everything else keeps working. Issues with the exact compiler error are welcome.

**The Static Mesh editor toolbar button is missing.**
Its menu name differs between engine versions. Use the Content Browser context menu or **Tools → Simple Collision Forge...** instead.

## Testing the geometry core

The core builds without Unreal against a tiny `CoreMinimal.h` stand-in:

```sh
sh Tests/run_core_test.sh
```

It needs only `g++` (C++17). The test builds a 400 × 400 × 300 box with a 100 × 200 doorway and checks, among other things:

- six planes are found and the door wall is split into three rectangles;
- the doorway is not covered by any box;
- "Behind" places the box inside the solid;
- a marker near a wall selects that wall's plane;
- a rotated quad is recovered exactly from four points;
- ray picking returns the front vertex or plane, and passes through the doorway.

## Project layout

```
SimpleCollisionForge/
├── SimpleCollisionForge.uplugin
├── README.md / README.ru.md
├── LICENSE
├── Source/SimpleCollisionForge/
│   ├── SimpleCollisionForge.Build.cs
│   └── Private/
│       ├── Core/SCFCore.h|cpp             geometry (engine-independent)
│       ├── SCFEditorUtils.h|cpp           mesh extraction, writing BodySetup, marker logic
│       ├── SCFSettings.h|cpp              settings object and presets
│       ├── SCFMarkerActor.h|cpp           editor-only marker actor
│       ├── SCFLODChain.h|cpp              LOD lookup by name, folder batch
│       ├── SCFPreviewViewport.h|cpp       own 3D preview viewport of the tool window
│       ├── SCFPickMode.h|cpp              viewport pick mode (isolated)
│       └── SimpleCollisionForgeModule.cpp menus, tool window
└── Tests/
    ├── CoreTest.cpp
    ├── run_core_test.sh
    └── Shim/CoreMinimal.h
```

## Contributing

Issues and pull requests are welcome. When reporting a bug, please include:

- Unreal Engine version;
- the `LogSCF` lines from the Output Log;
- for compile errors, the full compiler message.

For geometry changes, extend `Tests/CoreTest.cpp` and keep `Tests/run_core_test.sh` passing.

## License

> **License Notice**  
> This project is distributed **only** through [Fab](https://www.fab.com) and is licensed under the **Fab Standard License**.  
> It is **not** open source. See the [`LICENSE`](LICENSE) file for details.


## Presets, detail limit, zones (new)

- **Presets are files**: `<Project>/Config/SimpleCollisionForge/Presets/*.scfpreset` (plain `Property=Value` lines). Five defaults are created on first start: *1 Very rough, 2 Rough, 3 Balanced, 4 Precise, 5 Very precise*. Tune the values, type a name, press **Save preset**; pick any preset from the drop-down. Delete removes the file.
- **Detail limit**: *By count* (plane / shape limits) or *By density* (*Detail Density* = shapes per m² of surface: each plane gets density × its area shapes, largest pieces first, so detail per m² is the same everywhere; planes too small for half a shape are skipped; safety cap 4096).
- **Zones**: boxes in mesh-local space with their own *Detail Density / Shape Mode / Fill ratio / Hull vertices*. Every plane that touches a zone is built with the zone's settings (the whole plane, not only the part inside). Create from the preview: pick 2+ vertices, press **Zone from picks (Z)**, or use **Add zone**. Zones are drawn green. They are kept for the session only (not saved to disk).
- **Convex only** shape mode: no boxes at all; every shape (rectangles too) is a convex slab.
- **Preview**: view buttons (Front/Back/Left/Right/Top/Bottom), orbit buttons (turn / tilt / flip), and a `<` / `>` arrow to hide or show the preview panel.
- **Selection**: with *Follow Selection* on, the Target Mesh follows the selected actor in the level or the mesh / folder selected in the Content Browser (the latest selection wins; a folder gives its first mesh by name, use *Run on Content Browser selection* for the whole folder).
