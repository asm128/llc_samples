# Maya Tile Map

`maya_tile_map` is a Windows editor built on LLC's GND/RSM/RSW readers and `llc_engine`. It starts with a generated GND 1.7 map and RSM 1.5 pyramid. **Open GND**, **Open RSM**, and **Open RSW** accept real files. Opening an RSW looks for its GND next to the RSW and its first RSM under `model/` or next to the RSW.

Terrain, models, the selected tile, and its animated atlas sprite are engine entities and render nodes in one `SEngineScene`. One engine camera drives both LLC's software `drawScene` and D3D `d3dDrawEngineScene`, following `ssiege` and `llc_sample_geometry`. Press **C** for GDI or **D** for D3D; switching keeps the scene and camera. The editor's Win32 panels are overlaid on either engine viewport.

Both renderers consume the engine's opaque/alpha render list and six-plane camera frustum. The software renderer clips crossing triangles; D3D uses depth clipping. `llc_engine` also exposes an opt-in planar mirror pass for both renderers. This editor does not place mirror surfaces on the map.

## Build

Build the sibling `llc_latest_work` LLC and engine projects in Debug x64, then the editor. This example keeps build output outside both source trees:

```powershell
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\amd64\MSBuild.exe'
$llc = 'D:\enterprise\codebases\ProjectFileAuditor\llc_latest_work'
$samples = 'D:\enterprise\codebases\ProjectFileAuditor\llc_samples'
$build = 'C:\llc_projectfileauditor_build'
& $msbuild "$llc\llc\llc.vcxproj" /p:Configuration=Debug /p:Platform=x64 "/p:OutDir=$build\debug_x64\" /p:PostBuildEventUseInBuild=false /m:1
& $msbuild "$llc\llc_engine\llc_engine.vcxproj" /p:Configuration=Debug /p:Platform=x64 "/p:OutDir=$build\engine_debug_x64\" /p:BuildProjectReferences=false /p:PostBuildEventUseInBuild=false /m:1
& $msbuild "$samples\maya_tile_map\maya_tile_map.vcxproj" /p:Configuration=Debug /p:Platform=x64 "/p:LLCRoot=$llc" "/p:OutDir=$build\debug_x64\" "/p:EngineLibDir=$build\engine_debug_x64\" /p:BuildProjectReferences=false /p:PostBuildEventUseInBuild=false /m:1
```

`LLCRoot` selects the LLC checkout without editing the project. The project copies compiled engine `.cso` shaders next to the executable. The renderer loads those beside the executable and restores the caller's working directory.

Run `C:\llc_projectfileauditor_build\debug_x64\maya_tile_map.exe`. `--gnd <file>`, `--rsm <file>`, and `--rsw <file>` load real files at startup. The app reads bounded byte arrays and uses the LLC view overloads for all three formats. Add `--export-obj <file> --export-only` to write terrain OBJ and exit without opening the editor.

## Edit and export

Click a tile to select it. Press **E** or **Q**, or use **Raise tile** and **Lower tile**, to change its four corner heights by 0.5 world units. Corners on adjacent tiles move together wherever the shared border has no side skin. Right drag orbits the engine camera; the wheel zooms. **Export edited OBJ** writes the current terrain vertices and faces with the selection and edit count in comments. GND heights are divided by `TileScale` for preview and export, matching LLC's terrain geometry.

The selection sprite cycles through four generated atlas frames. For RSM files with animation keys, **Space** plays or pauses at the RSM 1.x millisecond rate; **[** and **]** step through the source keys exactly. `--rsm-frame <raw milliseconds>` selects a fixed frame and pauses playback, and `--sprite-frame <0..3>` selects a starting atlas frame. `--focus-model` moves the shared engine camera close to the model; `--isolate-animation` hides static model batches to inspect keyed geometry. The RSM timing follows the [RSM format specification note](https://github.com/rdw-archive/RagnarokFileFormats/issues/30).

The preview and OBJ omit faces whose GND skin index is `-1`. Both call LLC's `gndGenerateFaceGeometry` for top, front, right, back, and left faces, then drop zero-area side quads. Engine meshes and OBJ groups are built by 32×32 chunk, face direction, and texture; skin indices stay in contiguous order within each mesh. OBJ export shares vertex positions within each connected no-side-skin corner component, while skinned seams retain separate vertex indices and UVs stay per face. This follows the face classification in `tiled_terrain_editor` and the chunk/subset layouts in `GODS/GTerrain` and `CloneCraft`.

The editor currently colors each GND texture index with a solid palette color; it does not decode the source image texture. An RSW loads its first listed RSM model. RSM nodes with nonunit parent scaling use an accurate static pose because live pivot scaling is not represented by the current engine hierarchy.

For scripted GUI proof, `--export-on-edit <file>` writes the OBJ after each tile change in that same app process.
`--capture-initial <file>` and `--capture-on-edit <file>` save BMPs rendered inside the application process. `--capture-once` exits after the initial capture. `--capture-both <base>` renders the same scene and camera first with GDI, then D3D, saving `<base>_gdi.bmp` and `<base>_d3d.bmp` before exiting. The D3D image is read from the composed GPU backbuffer before Present.

For a command-line parser and export check:

```powershell
& '..\x64.Debug\maya_tile_map.exe' --verify-fixture --export-obj '.\edited_terrain.obj'
```

The separate `proof/proof_capture.vcxproj` builds a native isolated-desktop capture helper. Pass the executable, an output directory, and the three output paths as shown below. It finds the editor window, posts **E**, checks the two application-rendered captures for visible structure and pixel differences, probes responsiveness, and saves its own `PrintWindow` results separately. Inspect the application BMPs directly.

```powershell
$out = 'D:\temp\maya_tile_map_proof'
New-Item -ItemType Directory -Force $out | Out-Null
& '..\x64.Debug\maya_tile_map_proof.exe' '..\x64.Debug\maya_tile_map.exe' $out --capture-initial (Join-Path $out 'initial_app.bmp') --capture-on-edit (Join-Path $out 'raised_app.bmp') --export-on-edit (Join-Path $out 'raised.obj')
```
