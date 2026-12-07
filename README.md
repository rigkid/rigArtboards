# rigArtboards

![preview](examples/surface/img/preview.png)

Shared editing surface for RigKit editors that work in millimetre space.

**Artboard** = a named rect (`CArtboard` in **rigPlotComponent**). This pack draws and edits those boards: pan/zoom under the cursor, click/marquee select, selection gizmo, numeric transform fields.

## Dependencies

- **rigPlotComponent** - `CArtboard`, `CPathEditSelection`
- **rigVectorEditor** - `scalePath` / `rotatePath` / `translatePath`
- **rigImGui** - `Canvas2D.h` (pan/zoom/fit/sheets/grid/marquee), `PathChrome.h` (path/anchor/pen chrome), ImGui draw list / input

## Public headers (keep narrow)

| Header | Role |
|--------|------|
| `SurfaceXform.h` | Transient gesture state (`SurfaceDrag` / `SurfaceXform`) |
| `SurfaceSeam.h` | Shell pickables, overlay callbacks, apply hook (`SurfaceMap` over `CanvasMap2D`) |
| `SurfaceGizmo.h` | 8-handle + rotate-stem selection gizmo |
| `SurfaceNumeric.h` | X/Y/W/H/rotate fields for the selection |
| `SelectionBounds.h` | Union bbox across layers |
| `PathfinderPanel.h` | Shared Pathfinder Shape Modes + Pathfinders (`ImGuiPanel`) |
| `AlignPanel.h` | Shared Align & Distribute (`ImGuiPanel`, Selection / Artboard) |

Shells keep content drawing and undo APIs; the gizmo emits transforms through the apply hook. Pathfinder / Align take a mutate hook for undo.

## Style

Format first-party `src/` and `examples/` with clang-format before commit (never `third_party/`).

```bash
./tools/format.sh
./tools/install-hooks.sh    # once per clone - pre-commit formats staged C/C++
```

Hooks only look for `clang-format` on PATH and warn, without formatting, when it is missing. Put it on PATH:

- **Windows:** install [LLVM](https://github.com/llvm/llvm-project/releases) (enable "Add LLVM to the system PATH"), or `winget install LLVM.LLVM`, then open a new shell. Confirm: `clang-format --version`.
- **macOS:** `brew install clang-format`
- **Linux:** `sudo apt install clang-format`

From a RigKit host checkout, `./tools/install-hooks.sh` wires every pack repo. Full policy: [RigKit packs Style](https://github.com/rigkid/RigKit/blob/main/packs/README.md#style).

[API/docs](https://rigkid.github.io/rigArtboards/)
