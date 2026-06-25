# Real-Time Renderer

A real-time renderer built from scratch in **C++17 / OpenGL 3.3 / GLSL**,
implementing a modern physically based rendering pipeline: **PBR, image-based
lighting, shadow mapping, deferred shading, and HDR bloom**.

Dependencies (GLFW, GLAD, glm, tinyobjloader) are fetched automatically by
CMake — clone and build, no manual setup.

<!-- Replace the placeholders below with real screenshots / GIFs.
     Drop image files in a docs/ folder and update the paths. -->

![PBR metallic/roughness sphere grid](docs/pbr_grid.png)
*Cook-Torrance PBR sphere grid (rows = metallic, columns = roughness) lit by
image-based lighting, with directional shadows and a procedural HDR sky.*

| Deferred G-buffer (normals) | HDR bloom |
|---|---|
| ![normals](docs/gbuffer_normals.png) | ![bloom](docs/bloom.png) |

## Features

- **Physically based rendering** — Cook-Torrance BRDF with GGX normal
  distribution, Smith geometry, and Fresnel-Schlick, on a metallic-roughness
  workflow. ACES tone mapping and gamma-correct output.
- **Image-based lighting** — a procedural HDR sky is captured into an environment
  cubemap, then baked into a diffuse irradiance map, a roughness-mipped
  prefiltered specular map, and a BRDF integration LUT (split-sum approximation).
- **Shadow mapping** — directional light depth pass into a depth FBO, sampled
  with 3×3 PCF and slope-scaled bias to suppress acne and peter-panning.
- **Deferred shading** — a geometry pass fills a 4-target G-buffer (position,
  normal, albedo, metallic/roughness/ao); a single fullscreen pass lights every
  pixel; the skybox is composited via a depth blit.
- **HDR bloom** — bright-pass extraction and a separable Gaussian blur over
  ping-pong framebuffers, composited back into the scene.
- **Supporting systems** — first-person fly camera, OBJ model loading, procedural
  geometry (UV sphere / cube / plane), and an RAII wrapper layer over GL objects.

## Build

### Visual Studio 2022 (MSVC) — default

```sh
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
./build/bin/Release/renderer.exe
```

### MinGW (GCC) — alternative

```sh
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
./build/bin/renderer.exe
```

> The first configure downloads GLFW/GLAD/glm/tinyobjloader via CMake
> `FetchContent`, and GLAD generates its loader at build time using Python —
> make sure `jinja2` is installed (`python -m pip install jinja2`).

## Run & controls

```sh
./build/bin/Release/renderer.exe                 # PBR metallic/roughness sphere grid
./build/bin/Release/renderer.exe path/to/model.obj   # load an OBJ instead
```

- **Move:** `WASD`, `Q`/`E` down/up · **Look:** mouse · **Quit:** `Esc`
- **Render modes:** `0` forward · `1` G-buffer albedo · `2` normals ·
  `3` positions · `4` deferred shading · `5` deferred + bloom

  Modes `0` and `4` render through completely different paths (forward vs.
  deferred) yet produce the same image — a built-in correctness check. Mode `5`
  adds the HDR bloom glow around the sun and bright highlights.

## Architecture

The pipeline per frame (deferred + bloom path):

```
shadow depth pass ──► depth FBO
geometry pass ──────► G-buffer (position | normal | albedo | metal/rough/ao)
lighting pass ──────► HDR buffer   (PBR + IBL + shadows, one fullscreen quad)
skybox ─────────────► HDR buffer   (depth blit from G-buffer)
bloom ──────────────► screen       (bright-pass ► gaussian blur ► composite + tone map)
```

| File | Responsibility |
|------|----------------|
| `src/shader.*` | GLSL program compile/link + typed uniform setters |
| `src/mesh.*` | indexed VAO/VBO meshes + procedural geometry + checker texture |
| `src/camera.h` | first-person fly camera |
| `src/model_loader.*` | OBJ loading via tinyobjloader |
| `src/shadow_map.*` | directional-light depth FBO |
| `src/ibl.*` | environment capture, irradiance/prefilter/BRDF bake, skybox |
| `src/gbuffer.*` | deferred G-buffer (MRT) |
| `src/bloom.*` | HDR framebuffer + bloom post-processing |
| `shaders/` | all GLSL (PBR, IBL bake, deferred lighting, bloom, …) |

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

## Roadmap

- [x] **Stage 1** — Windowing, GLAD loader, VAO/VBO, shader pipeline, MVP
  transforms, depth testing, Blinn-Phong lit cube.
- [x] **Stage 2** — Indexed `Mesh`, procedural geometry, OBJ loading, textures,
  fly camera, multiple lights (directional + attenuated point lights).
- [x] **Stage 3** — Directional shadow mapping (depth FBO, 3×3 PCF, slope bias).
- [x] **Stage 4** — PBR (Cook-Torrance) + image-based lighting (irradiance,
  prefiltered specular, BRDF LUT).
- [x] **Stage 5** — Deferred shading (4-target G-buffer, fullscreen lighting).
- [x] **Stage 6** — HDR bloom post-processing.
- [ ] **Next** — SSAO, point-light (cubemap) shadows, normal mapping, loading
  real `.hdr` environment maps.
```
