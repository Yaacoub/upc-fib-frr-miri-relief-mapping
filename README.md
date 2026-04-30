# Relief Mapping

[![Course](https://img.shields.io/badge/Course-Fast_Realistic_Rendering-blue.svg)](https://www.fib.upc.edu/en)
[![Institution](https://img.shields.io/badge/Institution-UPC_FIB-red.svg)](https://www.fib.upc.edu/en)

This repository contains the source code, report and video demonstration for an attempt at a relief mapping viewer.

The application converts a mesh into six cube-face relief maps and reconstructs the visible surface at runtime by ray marching inside the fragment shader. The final viewer exposes UI controls, linear and binary search refinement, and error visualization.

For a detailed explanation of the project design, implementation, and the selected extensions, see the [project report](report/report.pdf).

## System Requirements

> [!IMPORTANT]
> The commands below assume you are running them from the `root` directory.

The project targets a modern C++ and Qt/OpenGL environment on macOS.

*   **Compiler:** A C++ compiler with **C++11** support or later.
*   **Build System:** **Qt qmake** and **make**.
*   **Libraries:** **Qt** and **glm**.
*   **Graphics API:** **OpenGL** development headers.

## Build and Run

### 1. Clean Previous Artifacts

```bash
rm -rf release .qmake.stash Makefile
```

### 2. Generate the Build System

```bash
/opt/homebrew/opt/qt/bin/qmake ViewerPBS.pro
```

### 3. Compile

```bash
make -j4
```

### 4. Run

```bash
cd release && ./ReliefMapping.app/Contents/MacOS/ReliefMapping && cd ..
```

## Controls

| Input | Action |
|---|---|
| Left mouse drag | Rotate |
| Right mouse drag | Zoom |
| Middle mouse drag | Pan |
| Shift + arrows | Pan |
| WASD / arrows | Navigate |
| File > Load Model | Open a `.ply` or `.obj` file |
| `Show Original Mesh` | Toggle the original mesh overlay |
| `Show Error` | Toggle the error visualization |
