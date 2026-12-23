# Maya Tile Map

`maya_tile_map` is a Windows editor built on LLC's GND/RSM/RSW readers and `llc_engine`. It starts with a generated GND 1.7 map and RSM 1.5 pyramid. **Open GND**, **Open RSM**, and **Open RSW** accept real files. Opening an RSW looks for its GND next to the RSW and its first RSM under `model/` or next to the RSW.

Terrain and models are engine entities and render nodes in one `SEngineScene`. The selected tile marker is generated editor geometry with four atlas frames in that same scene; it does not load a Ragnarok SPR file or use `llc_engine_sprite`. One engine camera drives both LLC's software `drawScene` and D3D `d3dDrawEngineScene`, following `ssiege` and `llc_sample_geometry`. Press **C** for GDI or **D** for D3D; switching keeps the scene and camera. The editor's Win32 panels are overlaid on either engine viewport.

Both renderers consume the engine's opaque/alpha render list and the six-plane camera frustum from LLC master. The software renderer clips crossing triangles; D3D uses depth clipping. This editor does not place mirror surfaces on the map.

## LLC dependencies

LLC master includes merged [#197](https://github.com/asm128/llc/pull/197) for GND/RSM/RSW readers and original SPR/ACT functions, [#213](https://github.com/asm128/llc/pull/213) for software scene parity, [#200](https://github.com/asm128/llc/pull/200) for shared frustum rendering, and [#214](https://github.com/asm128/llc/pull/214) for RSM animation. [#201](https://github.com/asm128/llc/pull/201) adds optional engine mirror passes; this editor has no mirror calls. The generated selection marker is separate from the original SPR/ACT functions.

## Build

Build from the `llc_samples` checkout root with an up-to-date sibling `llc` checkout. The editor project's default `LLCRoot` follows that sibling layout; the explicit `LLCRoot` property below also supports isolated checkouts. These Debug x64 commands keep build products outside the source trees:

```powershell
$msbuild = 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe'
$samples = (Get-Location).Path
$llc = (Resolve-Path '..\llc').Path
$build = 'C:\llc_projectfileauditor_build\maya_tile_map_Debug_x64'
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

The process-local `CL=/wd4505` applies only to the LLC diagnostic build because `llc_encoding.cpp:51` emits C4505 under `/WX`; it does not establish a strict LLC build pass. The editor build emits two MSB8028 project-reference intermediate-directory warnings with this isolated-output invocation, while the link succeeds. The editor copies compiled engine `.cso` shaders next to the executable, and the renderer restores the caller's working directory.

The Debug x64 LLC, engine, editor, and proof helper builds passed against LLC master `3c41a4b` on 2026-12-22. `--verify-fixture` exited successfully and exported a 121-vertex, 200-face OBJ. The native isolated-desktop GUI proof rendered and raised a tile in both GDI and D3D, reported a responsive window, and exported a 121-vertex, 200-face OBJ from each backend. Its application-generated initial and edited BMPs are the visual evidence; the helper's `PrintWindow` images were blank and are not counted as rendering proof.

Run `& "$build\out\maya_tile_map.exe"` in the same PowerShell session. `--gnd <file>`, `--rsm <file>`, and `--rsw <file>` load real files at startup. The app reads bounded byte arrays and uses the LLC view overloads for all three formats. Add `--export-obj <file> --export-only` to write terrain OBJ and exit without opening the editor.

## Edit and export

Click a tile to select it. Press **E** or **Q**, or use **Raise tile** and **Lower tile**, to change its four corner heights by 0.5 world units. Corners on adjacent tiles move together wherever the shared border has no side skin. Right drag orbits the engine camera; the wheel zooms. **Export edited OBJ** writes the current terrain vertices and faces with the selection and edit count in comments. GND heights are divided by `TileScale` for preview and export, matching LLC's terrain geometry.

The generated selection marker cycles through four atlas frames. For RSM files with animation keys, **Space** plays or pauses at the RSM 1.x millisecond rate; **[** and **]** step through the source keys exactly. `--rsm-frame <raw milliseconds>` selects a fixed frame and pauses playback, and `--sprite-frame <0..3>` selects a starting marker frame. `--focus-model` moves the shared engine camera close to the model; `--isolate-animation` hides static model batches to inspect keyed geometry. The RSM timing follows the [RSM format specification note](https://github.com/rdw-archive/RagnarokFileFormats/issues/30).

The preview and OBJ omit faces whose GND skin index is `-1`. Both call LLC's `gndGenerateFaceGeometry` for top, front, right, back, and left faces, then drop zero-area side quads. Engine meshes and OBJ groups are built by 32×32 chunk, face direction, and texture; skin indices stay in contiguous order within each mesh. OBJ export shares vertex positions within each connected no-side-skin corner component, while skinned seams retain separate vertex indices and UVs stay per face. This follows the face classification in `tiled_terrain_editor` and the chunk/subset layouts in `GODS/GTerrain` and `CloneCraft`.

For a GND file in a `data` directory, the editor loads its named BMPs from `data/texture` through `llc::bmpFileLoad`, including indexed-color BMP palettes. It keeps the decoded images across tile edits and shares one engine skin and surface between terrain batches that use the same texture. Missing BMPs and the generated demo use the palette colors. An RSW loads its first listed RSM model. RSM nodes with nonunit parent scaling use an accurate static pose because live pivot scaling is not represented by the current engine hierarchy.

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
