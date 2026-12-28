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
retaining their coordinates and values. Face culling prevents opposite
coincident faces from being drawn together. The faces of right-handed cells
in (I, J, K) order are oriented outward and those of left-handed cells inward,
so back faces are culled for right-handed grids and front faces for left-handed
grids (decided by the majority of sampled cells in the range). This is surface
rendering of individual cells, not volume rendering. Large ranges produce more
geometry; partially transparent cells may accumulate opacity along a viewing ray.

## 3D attribute browser

The 3D window has a dock integrated with the existing View / Attribute Browser
action. It is hidden by default, as in the 2D window. Select a zone and grid
point, cell, I-face, J-face, or K-face. Face means a cell boundary surface, not
a line edge. I/J/K sliders and spin boxes use one-based indices and permit
inspection of internal elements.

Selecting node, cell, or face contours in the object browser selects the
corresponding association and emphasizes the selected result in the table.
With click selection enabled, select an item in that zone in the object
browser and click its visible geometry. Use I/J/K for occluded elements.
A magenta point or wireframe shows the selected element through other geometry.
The highlight is not included in snapshots. Time changes update values at the
same indices.

The table contains the flat index, I/J/K, XYZ, and available numeric attributes.
Solver display names and value formatting are used where available. Coordinates
include the project XY offset but not display Z exaggeration. Cell/face
coordinates are arithmetic vertex means, not volume/area centroids.
If an association has no output arrays, only coordinates and the highlight
are available; missing result values are not synthesized.

While the browser is hidden, it does not update its table or render the view.
The point/cell locators used for click selection are built at the first click
and reused until the grid data changes.

Project XML stores visibility, association, I/J/K, and click-selection state.
The zone choice is not persisted. Only structured 3D grids are supported.

## Automated tests

`tst_post3d.cpp` is a Qt Test application (`post3dTest`) built as part of
`tests/tests.pro`. Since the classes under test are not exported from
iricPost3d, the project compiles their sources directly. It checks:

- exterior versus disconnected face counts, transparent surrounding cells with
  an opaque internal obstacle, and color/alpha;
- XML round trip and the default of projects without the flag;
- independent flags for each range in the range editors;
- face orientation and handedness detection for right- and left-handed grids;
- index/geometry/attribute lookup for all five associations on a deformed grid.

Run `post3dTest.exe` with the iRIC, Qt and VTK DLLs in `PATH`.

## Manual acceptance checks

1. With a cell-centered obstacle result, set surrounding cells transparent.
   Toggle interior drawing and confirm the enclosed obstacle appears only ON.
   Check with both right-handed and left-handed grids.
   Save/reopen and confirm the flag is retained independently for each range.
2. Open View / Attribute Browser. Select cell contours, click a visible cell,
   and verify the displayed I/J/K, coordinate/value and magenta cell outline.
3. Change K numerically to select an occluded cell; confirm value and highlight.
4. Select an I-face and a grid point and confirm face/point highlights.
5. Change the time step and confirm the same indices show updated values.
6. Take a snapshot and confirm the highlight is not included.
7. Save/reopen and confirm visibility, association, I/J/K and highlight are restored.

## 日本語の概要

今回の変更は、3Dセル中心コンターの内部セル描画と、3D属性ブラウザーの追加です。
内部描画は各Rangeの「範囲の内部も描画する」で切り替え、初期値はOFFです。
左手系の格子でも正しく描画されるよう、格子の向きに応じて裏面/表面のカリングを切り替えます。
属性ブラウザーは初期状態では非表示で、「表示」メニューの属性ブラウザーで表示します。
格子点・セル・I/J/K方向の面の位置と属性値を確認できます。
内部位置はI/J/Kで直接指定でき、紫色の点・枠で選択位置を示します（スナップショットには含まれません）。
面の結果値を表示するには、その方向の計算結果が出力されている必要があります。
ソルバーやdefinition.xmlの変更は今回のPRには含みません。
