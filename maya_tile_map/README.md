# Maya Tile Map

`maya_tile_map` is a Windows editor built on LLC's GND/RSM/RSW readers and `llc_engine`. It starts with a generated GND 1.7 map and RSM 1.5 pyramid. **Open GND**, **Open RSM**, and **Open RSW** accept real files. Opening an RSW looks for its GND next to the RSW and its first RSM under `model/` or next to the RSW.

Terrain and models are engine entities and render nodes in one `SEngineScene`. The selected tile marker is generated editor geometry with four atlas frames in that same scene; it does not load a Ragnarok SPR file or use `llc_engine_sprite`. One engine camera drives both LLC's software `drawScene` and D3D `d3dDrawEngineScene`, following `ssiege` and `llc_sample_geometry`. Press **C** for GDI or **D** for D3D; switching keeps the scene and camera. The editor's Win32 panels are overlaid on either engine viewport.

Both renderers consume the engine's opaque/alpha render list and the six-plane camera frustum from the current frustum branch. The software renderer clips crossing triangles; D3D uses depth clipping. This editor does not place mirror surfaces on the map.

## LLC dependencies

LLC master includes merged [#197](https://github.com/asm128/llc/pull/197) for GND/RSM/RSW readers and original SPR/ACT functions, and merged [#213](https://github.com/asm128/llc/pull/213) for software scene parity. [#199](https://github.com/asm128/llc/pull/199) was merged into #197 after #197 had entered master, so its animation files did not reach master; [#214](https://github.com/asm128/llc/pull/214) restores those same files there. The editor also needs [#200](https://github.com/asm128/llc/pull/200) for shared frustum rendering. [#201](https://github.com/asm128/llc/pull/201) adds optional engine mirror passes; this editor has no mirror calls. Until #214 and #200 merge, build against one LLC checkout containing both changes. The generated selection marker is separate from the original SPR/ACT functions.

## Build

For premerge testing, the local LLC integration checkout at `D:\enterprise\codebases\ProjectFileAuditor\llc_shared_vertex_final_validation` commit `bbe3ee4` combines master `d3e58eb`, the animation content restored by #214, frustum PR #200 at `fd07fef`, and mirror PR #201 at `92aeeb8`. Frustum clipping preserves the engine's separate position, normal, and UV arrays; the unused `SVertexPosition*` hierarchy is absent. The Debug x64 LLC, engine, editor, and proof helper builds passed. Paired GDI/D3D captures matched the previous validated images byte for byte, and the native GUI proof raised a tile and exported matching 121-vertex, 200-face OBJs in both backends. After #214 and #200 merge, point `LLCRoot` at the updated LLC master checkout. These Debug x64 commands keep build products outside the source trees:

```powershell
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
$llc = 'D:\enterprise\codebases\ProjectFileAuditor\llc_shared_vertex_final_validation'
$samples = 'D:\enterprise\codebases\SpriteSceneRepair\llc_samples'
$build = 'C:\llc_projectfileauditor_build\maya_tile_map_soa_Debug_x64'
New-Item -ItemType Directory -Force "$build\out", "$build\engine", "$build\int\llc", "$build\int\engine", "$build\int\editor" | Out-Null

$previousCL = $env:CL
try {
    $env:CL = '/wd4505'
    & $msbuild "$llc\llc\llc.vcxproj" /t:Build /p:Configuration=Debug /p:Platform=x64 "/p:OutDir=$build\out\" "/p:IntDir=$build\int\llc\" /p:PostBuildEventUseInBuild=false "/p:SolutionDir=$llc\" /m:2 /nologo /v:minimal
    if($LASTEXITCODE -ne 0) { throw 'LLC diagnostic build failed.' }
} finally { $env:CL = $previousCL }

& $msbuild "$llc\llc_engine\llc_engine.vcxproj" /t:Build /p:Configuration=Debug /p:Platform=x64 "/p:OutDir=$build\engine\" "/p:IntDir=$build\int\engine\" /p:PostBuildEventUseInBuild=false "/p:SolutionDir=$llc\" /m:2 /nologo /v:minimal
if($LASTEXITCODE -ne 0) { throw 'LLC engine build failed.' }

& $msbuild "$samples\maya_tile_map\maya_tile_map.vcxproj" /t:Build /p:Configuration=Debug /p:Platform=x64 "/p:LLCRoot=$llc" "/p:OutDir=$build\out\" "/p:IntDir=$build\int\editor\" "/p:EngineLibDir=$build\engine\" /p:BuildProjectReferences=false /p:ResolveProjectReferences=false /p:PostBuildEventUseInBuild=false "/p:SolutionDir=$samples\" /m:2 /nologo /v:minimal
if($LASTEXITCODE -ne 0) { throw 'Maya tile-map editor build failed.' }
```

The process-local `CL=/wd4505` applies only to the LLC diagnostic build because unchanged master `llc_encoding.cpp:51` emits C4505 under `/WX`; it does not establish a strict LLC build pass. The editor build produced two MSB8028 project-reference intermediate-directory warnings in the integrated check, while the direct link completed without warnings or errors. `LLCRoot` overrides the project's old checkout default without editing its project file. The editor copies compiled engine `.cso` shaders next to the executable, and the renderer restores the caller's working directory.

Run `& "$build\out\maya_tile_map.exe"` in the same PowerShell session. `--gnd <file>`, `--rsm <file>`, and `--rsw <file>` load real files at startup. The app reads bounded byte arrays and uses the LLC view overloads for all three formats. Add `--export-obj <file> --export-only` to write terrain OBJ and exit without opening the editor.

## Edit and export

Click a tile to select it. Press **E** or **Q**, or use **Raise tile** and **Lower tile**, to change its four corner heights by 0.5 world units. Corners on adjacent tiles move together wherever the shared border has no side skin. Right drag orbits the engine camera; the wheel zooms. **Export edited OBJ** writes the current terrain vertices and faces with the selection and edit count in comments. GND heights are divided by `TileScale` for preview and export, matching LLC's terrain geometry.

The generated selection marker cycles through four atlas frames. For RSM files with animation keys, **Space** plays or pauses at the RSM 1.x millisecond rate; **[** and **]** step through the source keys exactly. `--rsm-frame <raw milliseconds>` selects a fixed frame and pauses playback, and `--sprite-frame <0..3>` selects a starting marker frame. `--focus-model` moves the shared engine camera close to the model; `--isolate-animation` hides static model batches to inspect keyed geometry. The RSM timing follows the [RSM format specification note](https://github.com/rdw-archive/RagnarokFileFormats/issues/30).

The preview and OBJ omit faces whose GND skin index is `-1`. Both call LLC's `gndGenerateFaceGeometry` for top, front, right, back, and left faces, then drop zero-area side quads. Engine meshes and OBJ groups are built by 32×32 chunk, face direction, and texture; skin indices stay in contiguous order within each mesh. OBJ export shares vertex positions within each connected no-side-skin corner component, while skinned seams retain separate vertex indices and UVs stay per face. This follows the face classification in `tiled_terrain_editor` and the chunk/subset layouts in `GODS/GTerrain` and `CloneCraft`.

The editor currently colors each GND texture index with a solid palette color; it does not decode the source image texture. An RSW loads its first listed RSM model. RSM nodes with nonunit parent scaling use an accurate static pose because live pivot scaling is not represented by the current engine hierarchy.

For scripted GUI proof, `--export-on-edit <file>` writes the OBJ after each tile change in that same app process.
`--capture-initial <file>` and `--capture-on-edit <file>` save BMPs rendered inside the application process. `--capture-once` exits after the initial capture. `--capture-both <base>` renders the same scene and camera first with GDI, then D3D, saving `<base>_gdi.bmp` and `<base>_d3d.bmp` before exiting. The D3D image is read from the composed GPU backbuffer before Present.

For a command-line parser and export check:

```powershell
& "$build\out\maya_tile_map.exe" --verify-fixture --export-obj '.\edited_terrain.obj'
```

The separate `proof/proof_capture.vcxproj` builds a native isolated-desktop capture helper. Pass the executable, an output directory, and the three output paths as shown below. It finds the editor window, posts **E**, checks the two application-rendered captures for visible structure and pixel differences, probes responsiveness, and saves its own `PrintWindow` results separately. Inspect the application BMPs directly.

```powershell
$out = 'D:\temp\maya_tile_map_proof'
New-Item -ItemType Directory -Force $out | Out-Null
& $msbuild "$samples\maya_tile_map\proof\proof_capture.vcxproj" /t:Build /p:Configuration=Debug /p:Platform=x64 "/p:OutDir=$build\out\" "/p:IntDir=$build\int\proof\" /m:2 /nologo /v:minimal
if($LASTEXITCODE -ne 0) { throw 'Maya tile-map proof helper build failed.' }
foreach($renderer in 'gdi', 'd3d') {
    $modeOut = Join-Path $out $renderer
    New-Item -ItemType Directory -Force $modeOut | Out-Null
    & "$build\out\maya_tile_map_proof.exe" "$build\out\maya_tile_map.exe" $modeOut --renderer $renderer --capture-initial (Join-Path $modeOut 'initial_app.bmp') --capture-on-edit (Join-Path $modeOut 'raised_app.bmp') --export-on-edit (Join-Path $modeOut 'raised.obj')
    if($LASTEXITCODE -ne 0) { throw "$renderer GUI proof failed." }
}
```
