# Rendering and validation

[Back to Loom Studio](../README.md)

## Reproduce the denim close-up

Press **L** or open [Jeans.loom](../examples/Jeans.loom). Leave the CPU
backend selected, wait for **Ready**, then press **T**. The fixed export
**J** uses the same [recipe](../src/photo.h) independently of the editor.
The display rounds slider values, so loading the file is more precise than
copying them by hand.

| Setting | Value |
|---|---|
| Lift plan | Denim, 8 by 8 cells, 3 over 1 |
| Warp and weft | #103770 and #EEF7FF |
| Zoom and light direction | 84 and 51 |
| Luster and fiber twist | 52 and 48 |
| Macro bend and yarn width | 50 and 68 |
| Loose fibers and shadows | Both on |
| Photo sampling | 36 camera samples per pixel, up to five surface hits |

The other [examples](../examples/) include the colors, pattern, camera and
material settings. Gallery images are compressed for display. The chevron
and diamond swatches use a crop from a portrait render with a different
lens setting.

## Direct yarn reflection

**M** switches to the direct-light BRDF in
[cloth.frag](../shaders/cloth.frag). For each linear RGB channel the shader
uses

$$
f_r = \frac{\rho}{\pi} + k_s S_{\mathrm{IM}} N G,
\qquad
k_s = 0.145 L(0.7\sqrt{\rho}+0.3).
$$

- $\rho$ is the exposed yarn's color. $L$ is the **Luster** setting divided by 100.
- $S_{\mathrm{IM}}$ is the yarn scattering term from [scatter.glsl](../shaders/scatter.glsl).
  It includes angular scattering, masking, local curvature, surface area
  and a narrow band of fiber orientations that reflect toward the viewer.
- $N$ is a normalization derived from the weave and hemispherical reflectance.
  [yarns.h](../src/yarns.h) runs the same scattering function on the CPU for calibration.
- $G=\min(10,-\log(\max(10^{-6},g)))$ varies the glints using a local noise sample $g$.

With unit vectors $l$ and $v$ pointing toward the light and viewer, the
half-vector is $h=(l+v)/\lVert l+v\rVert$. The reflecting fiber tangent
is perpendicular to $h$. **Fiber twist** at zero selects a filament
yarn. A positive slider setting selects twisted staple fibers and changes
which part of the yarn meets this condition. **Yarn width** changes the
radius and how much of the surface the yarn covers.

The Studio preview integrates a finite light, adds fill and shadowing,
and uses spatial filtering as the weave recedes. Knit extends the
woven model to local frames along each loop. This is an independent
implementation with estimated material constants.

## Deformation

The [cloth solver](../src/fabric.h) uses 1/720 second substeps. Four
alternating XPBD sweeps constrain edges along both yarn axes, diagonals
and bending chords. Aerodynamic forces depend on the triangle orientation,
area and velocity relative to the air. The [vertex shader](../shaders/cloth.vert)
interpolates deformed positions at fixed rest coordinates, which keeps dye
and yarn features attached to the fabric as it moves.

The material can still stretch. Self-collision and two-way fluid coupling
are omitted. The strain tool measures the remaining distortion directly.

## Fiber transport

Photo mode builds [a periodic microstructure](../src/micro.h) from curved
chains of short capsules. Each chain keeps a fiber identity across segments.
A ray passing through an overlap between two segments of the same fiber
continues inside the fiber.

At an exposed boundary, [cotton.h](../src/cotton.h) samples Fresnel
reflection or refraction with an effective index of 1.55. Inside the
fiber it samples a scattering distance and applies absorption along
the path, with more dye near the surface. The path can then change
direction inside the cotton, exit or reflect internally. **B** changes
the maximum number of surface encounters between fibers. Several
internal events can occur during one encounter.

[photo.comp](../shaders/photo.comp) implements the GPU version. In
hybrid mode a shared work queue distributes rows between the CPU and
the GPU. The specific division depends on device speed. Finite sampling,
different floating-point arithmetic and different row assignments
cause small variations. The model approximates cotton and has not
been fitted to measured optical data for these swatches.

## Run the checks

Build the app first. The checks create or replace their own reports and
images in the build directory. In PowerShell, wait for the GUI executable
to exit before checking the report or starting the next test.

```powershell
function Invoke-LoomCheck([string]$check) {
    $run = Start-Process -FilePath .\build\LoomStudio.exe -ArgumentList $check -WindowStyle Hidden -PassThru -Wait
    if ($run.ExitCode) { throw "Loom Studio failed $check" }
}
Invoke-LoomCheck '--test'
.\strain.cmd
Invoke-LoomCheck '--studio-check'
# The next two checks require an OpenGL 4.3 compute driver.
Invoke-LoomCheck '--gpu-check'
Invoke-LoomCheck '--hybrid-check'
```

| Check | What it measures |
|---|---|
| --test | Reflectance, clipping, reciprocity, cotton optics, strain, pattern files, viewport changes and ray-traced images |
| strain.cmd | Edge, diagonal and cell-center distortion over six seconds at several drape settings |
| --studio-check | CPU reference images for knit, plain, twill, satin and denim |
| --gpu-check | GPU-only images against the CPU references |
| --hybrid-check | CPU + GPU images against the same references |
| --compare | Two full-size CPU denim renders with one and five surface hits, plus path counts |

The backend checks use 320 x 240 images with nine camera samples per pixel.
Each reports mean absolute RGB channel differences per pixel and for 8 x 8
block averages on a 0 to 255 scale. The test requires a mean block error
below 4. A compute fallback fails the GPU checks even if the image looks
correct.
