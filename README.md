# matus-blobs

Standalone GPL-3.0 Qt6 C++ QML plugin providing GPU SDF metaball/blob rendering with circular-arc fillets, velocity-driven spring deformation, analytical Gaussian CDF drop shadows, and optional 8×8 Bayer ordered dithering.

Adapted from [Caelestia's `Caelestia.Blobs`](https://github.com/caelestia-dots/shell) with Matushell's analytical Abramowitz & Stegun Gaussian CDF shadows and Arctic-style ordered dithering. Links only public `Qt6::Quick` (no Qt private headers).

## Requirements

- CMake ≥ 3.21
- Ninja (or Make)
- C++20 compiler
- Qt 6 (`Quick`, `Qml`, `ShaderTools` / `qsb`)

## Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## Install

```bash
cmake --install build --prefix /usr
```

Override the QML install directory (default `lib/qt6/qml`) with `-DINSTALL_QMLDIR=<path>`:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DINSTALL_QMLDIR=lib/qt6/qml
cmake --build build
cmake --install build --prefix /tmp/matus-blobs-stage
```

Installed layout:

- `<prefix>/<INSTALL_QMLDIR>/MatusBlobs/qmldir`
- `<prefix>/<INSTALL_QMLDIR>/MatusBlobs/matus-blobs.qmltypes`
- `<prefix>/<INSTALL_QMLDIR>/MatusBlobs/libmatus-blobsplugin.so`
- `<prefix>/<CMAKE_INSTALL_LIBDIR>/libmatus-blobs.so`

## QML API

```qml
import MatusBlobs
```

### `BlobGroup`

Shared group configuring SDF blending, fill color, analytical drop shadow, and optional Bayer dithering.

| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `smoothing` | `real` | `32.0` | Circular-arc `smin`/`smax` fillet radius in pixels. |
| `color` | `color` | `#4488ff` | Base fill color (supports alpha). |
| `cornerFill` | `bool` | `true` | Squares corners smoothly near junctions to prevent creases. |
| `shadowEnabled` | `bool` | `false` | Enables analytical Gaussian CDF drop shadows in `blob.frag`. |
| `shadowRadius` | `real` | `0.0` | Shadow falloff radius in pixels (also pads geometry AABBs). |
| `shadowColor` | `color` | `transparent` | Shadow tint color. |
| `shadowOpacity` | `real` | `0.0` | Shadow opacity multiplier (`0.0`–`1.0`). |
| `ditherEnabled` | `bool` | `false` | Quantizes coverage and shadow tone via an 8×8 Bayer matrix. |
| `ditherCellSize` | `real` | `4.0` | Bayer cell size in scene pixels (`>= 1.0`). |

### `BlobRect` (inherits `BlobShape`)

Rounded rectangle with per-corner radii, velocity-driven symmetric 2×2 spring deformation, and pairwise exclusions.

- `group` (`BlobGroup`)
- `radius` (`real`, default `0`)
- `topLeftRadius`, `topRightRadius`, `bottomLeftRadius`, `bottomRightRadius` (`real`, default `-1` → falls back to `radius`)
- `stiffness` (`real`, default `200.0`)
- `damping` (`real`, default `16.0`)
- `deformScale` (`real`, default `0.0005`)
- `deformMatrix` (`matrix4x4`, read-only, centered around item center)
- `rawDeformMatrix` (`matrix4x4`, read-only, uncentered deformation matrix)
- `exclude` (`list<BlobRect>`) — skips `smin` between excluded pairs
- `excludeCorners` (`list<BlobRect>`) — skips corner-squaring between excluded pairs

### `BlobInvertedRect` (inherits `BlobShape`)

Hollow outer frame (8-vertex indexed mesh) that smoothly unions with `BlobRect` items along its inner border.

- `group` (`BlobGroup`)
- `radius` (`real`, default `0`)
- `borderLeft`, `borderRight`, `borderTop`, `borderBottom` (`real`, default `0`)
- `deformMatrix`, `rawDeformMatrix` (`matrix4x4`, read-only)

## License

GPL-3.0-or-later — see [LICENSE](LICENSE).
