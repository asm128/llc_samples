# Model scene sample
Recovered from asm128/gpk origin/upgrade test_gpk_scene, now using SEngine::CreateEntityFromFile and llc_engine rendering.

Build llc_sample_scene in llc_samples.slnx; run from the bundle build output directory (configured in the project user settings).

Open displays the folder viewport. Use each row's Open button to enter a directory or load a model. The .., Previous and Next buttons provide navigation. A failed load preserves the current scene. Scene replacement uses existing pobj ownership.

STL and triangular OBJ with plain positive vertex indices are supported. OBJ texture/normal slash indices, negative indices and polygons are not implemented. Imported OBJ diffuse material colors are retained; full MTL shading is not implemented. The entity builder returns a parent entity with material-group children; the sample selects the existing psTerrestrial shader. No intermediate legacy scene is constructed. Debug loading is synchronous and can block the window while processing a large model.

The house, gear, info and spool STL models are Pablo's unchanged Tinkercad exports from asm128/gpk_data commit 306e5c59ac462ab4a175642c7c354fe99291aa3e (2021-05-06). The ESP8266 OBJ test model is in asm128/llc_data/vector/ESP8266 ESP-01; it is not duplicated here.

Requires the companion LLC scene_loader branch / PR37. Runtime evidence is from the integration checkout; isolated baseline PR-head and Linux runtime verification remain pending.
