# matus-blobs

Standalone GPL-3.0 Qt6 C++ QML plugin providing GPU SDF metaball/blob rendering with circular-arc fillets, velocity-driven spring deformation, and analytical Gaussian CDF drop shadows.

Adapted from [Caelestia's `Caelestia.Blobs`](https://github.com/caelestia-dots/shell) with Matushell's analytical Abramowitz & Stegun Gaussian CDF shadows. Links only public `Qt6::Quick` (no Qt private headers).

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
import QtQuick
import MatusBlobs

Item {
    width: 400
    height: 200

    BlobGroup {
        id: blobs
        color: "#4488ff"
        smoothing: 24
        shadowEnabled: true
        shadowRadius: 16
        shadowColor: "#000000"
        shadowOpacity: 0.35
    }

    BlobRect {
        group: blobs
        x: 40; y: 60; width: 120; height: 80; radius: 16
    }

    BlobRect {
        group: blobs
        x: 150; y: 60; width: 120; height: 80; radius: 16
    }
}
```

### `BlobGroup`

Shared group configuring SDF blending, coordinate space, fill color, and analytical drop shadow.

| Property | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `smoothing` | `real` | `32.0` | Circular-arc `smin`/`smax` fillet radius in pixels. |
| `color` | `color` | `#4488ff` | Base fill color (supports alpha). |
| `cornerFill` | `bool` | `true` | Squares corners smoothly near junctions to prevent creases. |
| `shadowEnabled` | `bool` | `false` | Enables analytical Gaussian CDF drop shadows in `blob.frag` (also requires `shadowRadius > 0`, `shadowOpacity > 0`, and non-transparent `shadowColor`). |
| `shadowRadius` | `real` | `0.0` | Shadow falloff radius in pixels (also pads geometry AABBs). |
| `shadowColor` | `color` | `transparent` | Shadow tint color. |
| `shadowOpacity` | `real` | `0.0` | Shadow opacity multiplier (`0.0`–`1.0`). |
| `coordinateRoot` | `Item` | `parent` (if `Item`) / `null` | Shared item coordinate space used to map all shapes in the group (`null` falls back to scene coordinates). Defaults to `BlobGroup`'s parent `Item` so scaling/translating an ancestor transforms the entire blob field cleanly. |

### `BlobRect` (inherits `BlobShape`)

Rounded rectangle with per-corner radii, velocity-driven symmetric 2×2 spring deformation, per-shape smoothing/shadow/frame controls, local elliptical body dents, and pairwise exclusions.

- `group` (`BlobGroup`)
- `radius` (`real`, default `0`)
- `topLeftRadius`, `topRightRadius`, `bottomLeftRadius`, `bottomRightRadius` (`real`, default `-1` → falls back to `radius`)
- `stiffness` (`real`, default `200.0`)
- `damping` (`real`, default `16.0`)
- `deformScale` (`real`, default `0.0005`)
- `castShadow` (`bool`, default `true`) — when `false`, participates in fill/fillet SDF (`mergedSdf`) but is excluded from the shadow SDF and shadow-casting `smin` pairs (for synthetic offscreen edge strips)
- `smoothing` (`real`, default `-1.0`) — per-shape smooth-union radius override (`< 0` inherits `BlobGroup.smoothing`; `>= 0` overrides joins involving this shape using `min(ki, kj)` for rect-rect pairs and `ki` for rect-frame joins; `0` disables fillet smoothing)
- `excludeInverted` (`bool`, default `false`) — skips smooth-union and corner-fill with `BlobInvertedRect`
- `dentCenter` (`point`, default `(0, 0)`) — elliptical body dent center in `BlobRect`-local coordinates (relative to top-left corner; mapped into the group's coordinate space)
- `dentRadii` (`size`, default `0x0`) — elliptical dent radii (`width` = `radiusX`, `height` = `radiusY`)
- `dentDepth` (`real`, default `0.0`) — smoothstep dent displacement in pixels (positive dents inward, negative bulges outward; AABBs automatically pad by `max(0, -dentDepth)`)
- `deformMatrix` (`matrix4x4`, read-only, centered around item center)
- `rawDeformMatrix` (`matrix4x4`, read-only, uncentered deformation matrix)
- `exclude` (`list<BlobRect>`) — symmetric opt-out list; skips `smin` and corner-squaring between excluded pairs
- `excludeCorners` (`list<BlobRect>`) — symmetric opt-out list; skips corner-squaring between excluded pairs

### `BlobInvertedRect` (inherits `BlobShape`)

Hollow outer frame (8-vertex indexed mesh) that smoothly unions with `BlobRect` items along its inner border. Zero-thickness (`<= 0`) borders are offset 2 px outside for fill/fillet continuity and expanded past `max(shadowRadius, maxSmoothing) + 2` in the shadow SDF so suppressed edges never bleed drop shadows.

- `group` (`BlobGroup`)
- `radius` (`real`, default `0`) — inner corner radius
- `outerRadius` (`real`, default `0`) — when `> 0`, clips both fill and shadow SDFs to `sdRoundedBox(p, outerCenter, outerHalfSize, outerRadius)`
- `borderLeft`, `borderRight`, `borderTop`, `borderBottom` (`real`, default `0`)
- `dents` (`var`, default `[]`) — JS array of up to 3 objects `{ x, y, radius, depth }` in `BlobInvertedRect`-local coordinates applying smoothstep jelly-slap dents to the inner frame SDF (positive dents the band inward toward the outer edge, negative bulges into the hole; mesh hole inset expands for inward bulges)
- `deformMatrix`, `rawDeformMatrix` (`matrix4x4`, read-only, always identity on `BlobInvertedRect`)

## Limits & Notes

- **Active rect cap:** Each `BlobGroup` evaluates up to **16** overlapping visible `BlobRect` items per shape (`k_maxRects = 16`).
- **Single frame per group:** Each `BlobGroup` supports at most one `BlobInvertedRect`.
- **Visibility:** Shapes with `visible: false` are automatically excluded from SDF evaluation and owner arbitration.
- **Per-item opacity:** Because overlapping shapes use single-owner shading, mixing different `opacity` values on overlapping shapes in the same group will show a seam at the owner boundary; apply group-level opacity on a parent container instead.
- **Same window:** All shapes in a `BlobGroup` must belong to the same `QQuickWindow`.

## License

GPL-3.0-or-later — see [LICENSE](LICENSE).
