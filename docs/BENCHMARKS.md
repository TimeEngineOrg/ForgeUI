# ForgeUI Benchmarks & Comparisons

Measured on `1280×720`, OpenGL 3.3 Core, Intel UHD 770 (Release builds).

---

## Workload Benchmarks (ForgeUI vs Dear ImGui v1.91.8)

| Workload (`1280×720`, OpenGL 3.3 Core, Intel UHD 770) | ForgeUI | Dear ImGui v1.91.8 | Delta |
| :--- | :--- | :--- | :--- |
| **Showcase 2-Window UI (Dynamic)** | `0.188 ms` CPU / `1.175 ms` GPU / `3 DC` / `0.28 MiB` RAM | `0.247 ms` CPU / `0.381 ms` GPU / `9 DC` / `0.40 MiB` RAM | **`1.32×` CPU, `3 vs 9 DC`, `1.43×` less RAM, `1.12×` smaller buf** |
| **Static Showcase UI (Retained Cache)** | `0.120 ms` CPU / `0.770 ms` GPU / `3 DC` / `0.28 MiB` RAM | `0.198 ms` CPU / `0.443 ms` GPU / `9 DC` / `0.40 MiB` RAM | **`1.65×` CPU, `3 vs 9 DC`, `1.43×` less RAM** |
| **10,000 Rounded Cards + Borders** | `0.547 ms` CPU / `0.688 ms` GPU / `1 DC` / `2.45 MiB` RAM | `4.441 ms` CPU / `4.205 ms` GPU / `7 DC` / `13.11 MiB` (`18.00` peak) | **`8.12×` CPU, `6.11×` GPU, `7.86×` smaller buf, `5.35×` less RAM** |
| **50,000 Buttons (Scrolled/Clipped)** | `1.081 ms` CPU / `0.255 ms` GPU / `2 DC` / `2.45 MiB` RAM | `2.074 ms` CPU / `0.276 ms` GPU / `2 DC` / `13.13 MiB` (`18.00` peak) | **`1.92×` CPU, `1.08×` GPU, `5.36×` less RAM** |
| **50,000 Buttons (Raw Unclipped)** | `2.352 ms` CPU / `1.384 ms` GPU / `4 DC` / `9.14 MiB` RAM | `4.545 ms` CPU / `5.213 ms` GPU / `7 DC` / `13.13 MiB` (`18.00` peak) | **`1.93×` CPU, `3.77×` GPU, `1.57×` smaller buf, `1.44×` less RAM** |
| **100,000 Stress Quads** | `4.724 ms` CPU / `2.024 ms` GPU / `7 DC` / `17.89 MiB` RAM | `8.899 ms` CPU / `10.324 ms` GPU / `13 DC` / `29.03 MiB` (`40.01` peak) | **`1.88×` CPU, `5.10×` GPU, `1.57×` smaller buf, `1.62×` less RAM** |
| **D-GUI Persistent SceneBuf (10k cards, 1 dirty)** | `0.143 ms` CPU / `0.866 ms` GPU / `1 DC` / `32 B/f` / `0.34 MiB` | — | **`10,000` cards, `32 B/frame` upload** |
| **Radial Menu (8-Slice Wheel)** | `0.098 ms` CPU / `380` verts / `13.0 KiB` | `0.068 ms` CPU / `1,714` verts / `46.2 KiB` | **`4.5×` fewer verts, `3.6×` smaller buf** |
| **Gameplay HUD** | `0.027 ms` CPU / `612` verts / `20.9 KiB` / `3 DC` | `0.050 ms` CPU / `1,398` verts / `35.2 KiB` / `1 DC` | **`1.85×` faster CPU, `2.28×` fewer verts** |
| **In-Game Settings Menu** | `0.036 ms` CPU / `1,020` verts / `34.9 KiB` / `2 DC` | `0.055 ms` CPU / `1,044` verts / `24.0 KiB` / `2 DC` | **`1.53×` faster CPU, `2 vs 2 DC`** |

---

## Architectural Comparison

| Feature | Electron / WebViews | Dear ImGui | egui (Rust) | **ForgeUI (C++20)** |
| :--- | :--- | :--- | :--- | :--- |
| **Paradigm** | Retained DOM / HTML | Immediate-mode | Immediate-mode | **Immediate-mode Flexbox** |
| **Memory Footprint** | 150MB – 500MB+ | ~10MB | ~15MB | **< 4MB Contiguous Arena** |
| **Layout Model** | Full CSS Engine | 1-Pass Cursor | Simple Auto-layout | **2-Pass Flexbox (Measure + Arrange)** |
| **Memory Architecture** | Garbage-collected heap | Dynamic heap (`ImVector`) | Rust alloc / Vec | **Zero-Heap Hot-Path (Linear SoA)** |
| **Multithreading** | Main thread / IPC | Single-threaded | Single-threaded | **Work-stealing `ForgeJobSystem`** |
| **Multi-Language Interop** | IPC / Node FFI | C++ only (cimgui wrappers) | Rust-ecosystem centric | **Zero-overhead C-ABI (C++, Rust, Zig, C#)** |
| **Viewport State Isolation** | N/A (separate window) | Manual user wrappers | Native wgpu integration | **14-point automatic state backup & restore** |

---

## Cross-Backend Pixel Parity (`1280×720`)

| Comparison | Mean RGB Diff | Max Diff | Exact (`0`) | Within `±1/255` |
| :--- | :--- | :--- | :--- | :--- |
| **DX11 vs OpenGL 3.3** | `0.1079/255` | `1/255` | `75.51%` | **`100.00%`** |
| **GLES 3.00 vs OpenGL 3.3** | `0.0005/255` | `1/255` | **`99.93%`** | **`100.00%`** |
| **DX11 vs GLES 3.00** | `0.1084/255` | `2/255` | `75.45%` | **`100.00%`** |

*Vulkan supports SDK-free `volk` builds (`FORGE_VULKAN_USE_VOLK=ON`) or the LunarG Vulkan SDK; Metal is macOS-only (verified via GitHub Actions CI).*

---

## 100,000-Element Stress Test (`ForgeStressTest`, Release)

| Metric | Result |
| :--- | :--- |
| **Initial `ForgeContext` RAM** | `0.17 MiB` |
| **Warmed `ForgeContext` RAM** | `37.19 MiB` |
| **Single-Core Layout (100,001 elements)** | `3.402 ms` (`29.39 M elem/sec`) |
| **Steady-State Allocations** | `0` |
| **Parallel Vertex Generation** | `3.496 ms` (`400,004` verts / `600,006` idx / `8` chunked cmds) |
