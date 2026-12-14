# Structured 3D visualization: interior cells and attribute inspection

## Interior cell contours

Open the properties of a cell-center contour and select a range. Enable
**Draw the interior of the range** (Japanese: **範囲の内部も描画する**) to include
interior cell faces. The default is disabled; each range stores its own flag.
Existing projects without the flag retain the exterior-only behavior.
The existing color map, including opacity, applies to the cell faces.
For example, make `Obstacle_Cell = 0` transparent and `Obstacle_Cell = 1`
opaque to reveal obstacles inside a single range.

The implementation disconnects cells with `vtkShrinkFilter` at factor 1,
retaining their coordinates and values. Backface culling prevents opposite
coincident faces from being drawn together. This is surface rendering of
individual cells, not volume rendering. Large ranges produce more geometry;
partially transparent cells may accumulate opacity along a viewing ray.

## 3D attribute browser

The 3D window has a dock integrated with the existing View / Attribute Browser
action. Select a zone and grid point, cell, I-face, J-face, or K-face. Face means
a cell boundary surface, not a line edge. I/J/K sliders and spin boxes use
one-based indices and permit inspection of internal elements.

Selecting node, cell, or face contours in the object browser selects the
corresponding association and emphasizes the selected result in the table.
With click selection enabled, select an item in that zone in the object
browser and click its visible geometry. Use I/J/K for occluded elements.
A magenta point or wireframe shows the selected element through other geometry.
Time changes update values at the same indices.

The table contains the flat index, I/J/K, XYZ, and available numeric attributes.
Solver display names and value formatting are used where available. Coordinates
include the project XY offset but not display Z exaggeration. Cell/face
coordinates are arithmetic vertex means, not volume/area centroids.
If an association has no output arrays, only coordinates and the highlight
are available; missing result values are not synthesized.

Project XML stores visibility, association, I/J/K, and click-selection state.
The zone choice is not persisted. Only structured 3D grids are supported.
Large grids, multiple zones, and strongly distorted grids need further
interactive performance and picking-accuracy testing.

## Automated checks (Windows)

Build/configure `libs/post/post3d/post3d.pro` with qmake first, retaining the
generated `iricPost3d.vcxproj`. Build against matching iRIC libraries. From a
Visual Studio x64 developer command prompt, run (replace the example paths):

```bat
python tests/post3d/run_windows_tests.py --repo . --qt C:/Qt/5.14.2/msvc2017_64 --vtk C:/deps/vtk-8.2.0/release --runtime C:/iRIC/guis/prepost --build C:/temp/iric-post3d-tests
```

The runner compiles the changed extraction/selection helpers and range widgets
directly, using the dependency list from the generated project and matching
Qt/VTK/iRIC libraries. It does not depend on locally installed Python packages.
It does not run a full application GUI test or replace the application's CI.

- `test_internal_cells.cpp`: exterior versus disconnected face counts;
  transparent surrounding cells with an opaque internal obstacle; color/alpha;
  old-project default and XML round-trip; independent range settings; indices.
- `test_3d_attribute_selection.cpp`: 182 elements on a deformed structured
  grid, all five associations, independent native iRIC index APIs, bounds,
  geometry, attribute association, and changed values.

## Manual acceptance checks

1. With a cell-centered obstacle result, set surrounding cells transparent.
   Toggle interior drawing and confirm the enclosed obstacle appears only ON.
   Save/reopen and confirm the flag is retained independently for each range.
2. Select cell contours, click a visible cell, and verify the displayed I/J/K,
   coordinate/value and magenta cell outline.
3. Change K numerically to select an occluded cell; confirm value and highlight.
4. Select an I-face and a grid point and confirm face/point highlights.
5. Change the time step and confirm the same indices show updated values.
6. Save/reopen and confirm association, I/J/K and highlight are restored.

The original feature build was tested on Windows with VS2022, Qt 5.14.2 and
VTK 8.2. The requesting user also confirmed operation of the distributed
test build on 2026-12-14. Synthetic display fixtures are not physical simulations.

## 日本語の概要

今回の変更は、3Dセル中心コンターの内部セル描画と、3D属性ブラウザーの追加です。
内部描画は各Rangeの「範囲の内部も描画する」で切り替え、初期値はOFFです。
属性ブラウザーでは格子点・セル・I/J/K方向Faceの位置と属性値を確認できます。
内部位置はI/J/Kで直接指定でき、紫色の点・枠で選択位置を示します。
Faceの結果値を表示するには、その方向の計算結果が出力されている必要があります。
ソルバーやdefinition.xmlの変更は今回のPRには含みません。
