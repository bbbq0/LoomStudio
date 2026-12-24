# Loom Studio (C++ / OpenGL)

An interactive Windows app for designing and rendering woven and knitted cloth.
Paint the over-under pattern, import a two-color motif or lay out a row of knit
stitches. The editor shows the yarns on a hanging swatch as you turn the
light, change the twist or let the wind catch the fabric.

Zoom in with **Photo** to trace light through individual cotton fibers.
The same executable runs the real-time OpenGL preview, CPU ray tracer and
optional GPU compute renderer.

[Download the Windows x64 app](https://github.com/bbbq0/LoomStudio/releases/latest/download/LoomStudio.exe) ·
[Browse the editable examples](examples/)

**Narrated introduction** (1 min 49 s) · [Full HD, 1080p, 174 MB](https://github.com/bbbq0/LoomStudio/releases/download/v1.0.0/Loom-Studio-narrated.mp4) · [Phone copy, 720p, 29 MB](https://github.com/bbbq0/LoomStudio/releases/download/v1.0.0/Loom-Studio-narrated-share.mp4)

## Gallery

All seven close-ups are ray-traced renders from Loom Studio at 36 camera
samples per pixel. Each fabric name links to its editable pattern. The last
panel shows the real-time cloth simulation.

| | |
|---|---|
| ![Indigo denim with an exposed white weft](docs/gallery/denim.webp)<br>**[Indigo denim](examples/Jeans.loom)** · 3/1 twill | ![Green and cream stitches forming diamonds](docs/gallery/spruce.webp)<br>**[Diamond knit](examples/Spruce.loom)** · two-color stockinette |
| ![Alternating flax and cream yarns](docs/gallery/plain.webp)<br>**[Plain weave](examples/Plain.loom)** · one over, one under | ![Long red floats with small peach crossings](docs/gallery/satin.webp)<br>**[Cotton satin](examples/Satin.loom)** · eight-end repeat |
| ![Mint diagonals on teal](docs/gallery/twill.webp)<br>**[Teal twill](examples/Twill.loom)** · 2/2 repeat | ![Gold and russet zigzags](docs/gallery/chevron.webp)<br>**[Chevron twill](examples/Chevron.loom)** · reversing the diagonal |
| ![Rust and gold loops](docs/gallery/knit.webp)<br>**[Stockinette knit](examples/Knit.loom)** · colored stitches | ![A hanging denim swatch moving in the wind](docs/gallery/drape.webp)<br>**Wind and drape** · five supports, moving air |

## Try it

1. Run **LoomStudio.exe**. Press **Space** to animate the denim swatch.
   Right-drag to orbit and use the wheel to zoom. Press **Home** to reset the cloth.
2. Press **L** to load the jeans close-up. The first two passes give quick
   previews. Wait for **Ready** to see the 960 x 720 final image. Press **T**
   to save the ray-traced PNG. **J** exports the fixed jeans example on the
   CPU without replacing the current design.
3. Press **Ctrl+O** to load a different [example](examples/). Change the colors
   or paint the grid. Each edit restarts refinement. **Ctrl+S** saves the
   pattern and its Photo settings.

### From plain weave to twill

Each cell in the lift plan chooses which yarn crosses on top. Here, two warp
yarns pass over two weft yarns, with the start offset by one cell on each row.
In Knit, a cell chooses the color of a loop.

![The editor changing a plain weave into a teal and gold twill](docs/gallery/editor.webp)

Choose a 4, 8, 16 or 32 cell repeat. **Import image** fits a picture to the
grid and thresholds it into the two yarn colors. It captures a motif and
doesn't infer the physical weave of a photographed textile. Save your design
before switching presets.

## Requirements

- Windows x64 and a desktop OpenGL 3.3 compatibility driver.
- OpenGL 4.3 compute support for GPU-assisted Photo rendering. The CPU
  path works with the 3.3 preview and takes over if compute setup fails.
- The release EXE includes the shaders and C++ runtime. No installer,
  separate rendering engine or network service is needed.

## Build

Install Visual Studio 2022 or its Build Tools with **Desktop development
with C++** and the Windows SDK. Run from the repository root in PowerShell.

```powershell
.\build.cmd
.\build\LoomStudio.exe
```

The script finds the x64 toolchain with `vswhere`. Rebuild after editing
a shader. The standalone EXE can be moved out of the build directory.

## Controls

| Action | Input |
|---|---|
| Paint a pattern | Click or drag in the grid |
| Pan, orbit, zoom | Left drag, right drag, mouse wheel |
| Recenter camera | R |
| Toggle wind / return to the rest shape | Space / Home |
| Compare Studio shading with the direct yarn model | M |
| Toggle Photo / frame a close-up | P / A |
| Switch CPU and CPU + GPU Photo rendering | G |
| Switch between one and five surface hits | B |
| Load jeans / export the fixed example | L / J |
| Open / save a design | Ctrl+O / Ctrl+S |
| Save current preview / ray-traced PNG | Ctrl+E / T |
| Cancel a render | Esc |

The **Photo** preview refines when the cloth and camera stop moving. Pause
wind before comparing details. Denim starts on CPU for repeatable exports.
Other fabrics start with CPU + GPU. Small numerical differences between
the two backends can change individual pixels.

## How it works

- **Geometry.** Woven yarns follow curved paths over and under neighboring
  threads. A continuous looping course forms stockinette. Coarse views of
  denim use filtered coverage and slopes so hundreds of threads fit on screen.
- **Drape.** An XPBD solver advances a 41 x 41 lattice with gravity, bending
  constraints and aerodynamic forces. Yarns and dye follow material coordinates
  measured on the resting sheet. Large folds can still intersect.
- **Reflection.** The Irawan-Marschner model predicts which fibers reflect
  light toward the camera. Luster scales the highlight, twist changes its
  location, and width changes coverage. Studio adds shadowing, fill light
  and variation along the yarns.
- **Photo.** Rays can reflect at a fiber surface, refract into cotton, scatter
  inside it and emerge into nearby yarns. Absorption depends on the dye and
  distance traveled. The CPU and GPU divide scanlines between them.

See [Rendering and validation](docs/rendering.md) for the BRDF, jeans
settings, optical assumptions and reproducible tests.

## Source layout

| Path | Contents |
|---|---|
| [src/main.cpp](src/main.cpp) | Win32 editor, mouse input, image import and pattern files |
| [src/yarns.h](src/yarns.h), [src/fabric.h](src/fabric.h) | Yarn geometry, material calibration and cloth motion |
| [src/renderer.h](src/renderer.h), [shaders/](shaders/) | OpenGL preview, shadows and shared scattering code |
| [src/micro.h](src/micro.h), [src/cotton.h](src/cotton.h) | Individual fibers, intersections and light transport |
| [src/trace.h](src/trace.h), [src/gpu.h](src/gpu.h), [src/preview.h](src/preview.h) | CPU and compute tracing, scheduling and progressive display |
| [src/tests.h](src/tests.h), [src/photo-tests.h](src/photo-tests.h) | Numerical checks and render comparisons |
| [examples/](examples/) | Seven editable `.loom` designs |

## References

- Piti Irawan, [Appearance of Woven Cloth](https://hdl.handle.net/1813/8331), Cornell PhD thesis, 2007.
- Piti Irawan and Steve Marschner, [Specular Reflection from Woven Cloth](https://www.cs.cornell.edu/~srm/publications/TOG12-cloth.html), ACM Transactions on Graphics, 2012.
- [Mitsuba's woven cloth implementation](https://github.com/mitsuba-renderer/mitsuba/blob/master/src/bsdfs/irawan.cpp) informed the scattering conventions and normalization.
- Keenan Crane, [A Simple Parametric Model of Plain-Knit Yarns](https://www.cs.cmu.edu/~kmcrane/Projects/Other/YarnCurve.pdf), 2023.
- Miles Macklin et al., [Small Steps in Physics Simulation](https://mmacklin.com/smallsteps.pdf), 2019.
