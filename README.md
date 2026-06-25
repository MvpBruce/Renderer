# Renderer

A real-time renderer built from scratch in **C++17 / OpenGL 3.3 / GLSL**.

This is a learning-in-public project to explore real-time rendering techniques.
Dependencies (GLFW, GLAD, glm) are fetched automatically by CMake — no manual
setup required.

## Build (Windows)

### Visual Studio 2022 (MSVC) — default

```sh
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
./build/bin/Release/renderer.exe
```

VS is a multi-config generator, so the config is chosen at build time
(`--config Release` or `--config Debug`) and the binary lands under a
matching subfolder (`build/bin/Release/`).

### MinGW (GCC) — alternative

```sh
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
./build/bin/renderer.exe
```

Use a separate build directory if you want both toolchains side by side
(you cannot switch generators inside an existing build dir).

> First configure downloads GLFW/GLAD/glm via CMake `FetchContent`, and GLAD
> generates its loader at build time using Python — make sure `jinja2` is
> installed (`python -m pip install jinja2`).

### Run

```sh
./build/bin/Release/renderer.exe                 # PBR metallic/roughness sphere grid
./build/bin/Release/renderer.exe path/to/model.obj   # load an OBJ instead
```

**Controls:** `WASD` move, `Q`/`E` down/up, mouse to look, `Esc` to quit.

**Render modes:** `0` forward · `1` G-buffer albedo · `2` normals ·
`3` positions · `4` deferred shading · `5` deferred + bloom. Modes `0` and `4`
should look identical — that's the deferred-shading correctness check; `5` adds
the HDR bloom glow around the sun and bright highlights.

## Roadmap

- [x] **Stage 1** — Windowing, GLAD loader, VAO/VBO, shader pipeline, MVP
  transforms, depth testing, Blinn-Phong lit spinning cube.
- [x] **Stage 2** — Indexed `Mesh` abstraction, procedural geometry
  (UV sphere / cube), OBJ model loading (tinyobjloader), textured surfaces
  (UVs + sampler), a first-person fly camera, and multiple lights
  (1 directional + 3 orbiting point lights with distance attenuation).
- [x] **Stage 3** — Directional shadow mapping: a depth-only pass renders the
  scene from the light into a depth FBO, and the main pass samples it with 3x3
  PCF and slope-scaled bias for soft, acne-free shadows on a ground plane.
- [x] **Stage 4a** — Physically based rendering: Cook-Torrance BRDF
  (GGX normal distribution, Smith geometry, Fresnel-Schlick) with the
  metallic-roughness workflow, ACES HDR tone mapping, and gamma correction.
  Default scene is the classic metallic/roughness sphere grid.
- [x] **Stage 4b** — Image-based lighting: a procedural HDR sky is captured into
  an environment cubemap, then baked into a diffuse irradiance map, a
  roughness-mipped prefiltered specular map, and a BRDF integration LUT
  (split-sum approximation). The PBR ambient term and a tone-mapped skybox both
  sample these. (Swapping the procedural sky for a loaded `.hdr` is a localized
  change to the capture step.)
- [x] **Stage 5** — Deferred shading: a geometry pass fills a 4-target G-buffer
  (position, normal, albedo, metallic/roughness/ao); a fullscreen pass lights it
  with the full PBR + IBL + shadow model, then composites the skybox via a depth
  blit. Toggle render modes with number keys (see below).
- [x] **Stage 6** — HDR bloom: the deferred scene renders into a linear HDR
  buffer; a bright-pass extract, a separable Gaussian blur (ping-pong FBOs), and
  a composite pass add the glow and tone map to the screen (mode `5`).

## Tech

| Area | Choice |
|------|--------|
| Language | C++17 |
| Graphics API | OpenGL 3.3 core |
| Windowing/Input | GLFW |
| GL loader | GLAD2 |
| Math | glm |
| Model loading | tinyobjloader |
| Build | CMake (FetchContent) |
