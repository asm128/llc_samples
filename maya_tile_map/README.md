# Maya Tile Map

`maya_tile_map` is a standalone Windows editor for LLC's GND terrain and RSM model readers. It starts with a generated GND 1.7 map and RSM 1.5 pyramid, so it can render without external assets. The **Open GND**, **Open RSM**, and **Open RSW** controls accept real files. Opening an RSW looks for its GND next to the RSW and its first RSM under `model/` or next to the RSW.

## Build

Build the sibling `llc_latest_work/llc/llc.vcxproj` in Debug x64, then run:

```powershell
& 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe' maya_tile_map\maya_tile_map.vcxproj /p:Configuration=Debug /p:Platform=x64 /p:BuildProjectReferences=false /m:1 /nologo
```

`LLCRoot` selects another LLC checkout without changing this project file. The default is the sibling `llc_latest_work` directory in this workspace. In another checkout layout, add `/p:LLCRoot=<absolute-LLC-checkout-path>` to the build command after building that checkout's Debug x64 library.

Run `../x64.Debug/maya_tile_map.exe` from the parent member directory. `--gnd <file>`, `--rsm <file>`, and `--rsw <file>` load real files at startup. The app reads bounded byte arrays and uses the LLC view overloads for all three formats. Add `--export-obj <file> --export-only` to write terrain OBJ and exit without opening the editor.

## Edit and export

Click a tile to select it. Press **E** or **Q**, or use **Raise tile** and **Lower tile**, to change its four corner heights by 0.5 world units. Corners on adjacent tiles move together wherever the shared border has no side skin. Right drag orbits; the wheel zooms. **Export edited OBJ** writes the current terrain vertices and faces with the selection and edit count in comments. GND heights are divided by `TileScale` for preview and export, matching LLC's terrain geometry.

The preview and OBJ omit faces whose GND skin index is `-1`. OBJ export calls LLC's `gndGenerateFaceGeometry` for top, front, right, back, and left faces, then drops zero-area side quads. It groups emitted triangles by 32×32 chunk, face direction, and texture; skin indices stay as ordered subsets inside each group. Vertex positions are shared within each connected no-side-skin corner component, while skinned seams retain separate vertex indices and UVs stay per face. This follows the face classification in `tiled_terrain_editor` and the chunk/subset layouts in `GODS/GTerrain` and `CloneCraft`.

For scripted GUI proof, `--export-on-edit <file>` writes the OBJ after each tile change in that same app process.
`--capture-initial <file>` and `--capture-on-edit <file>` save BMPs rendered inside the application process, including when it runs on an isolated desktop.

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
