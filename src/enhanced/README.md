# StrikeCommanderEnhanced

Optional extensions of Strike Commander that live outside the original classes, in the `neosc_enhanced` and `neops_enhanced`
executables. The original `neosc` and `neops` are not affected.

The enhanced games are on R4nkine (`src/r4game`, refer to `README_R4NKINE.md`): `EnhancedStrike : EnhancedOrbit<R4Strike>`,
and `R4Renderer`, `R4Screen`, `R4VGA`, `R4Loader`, `R4Timer` and `R4Mixer` in the `main`. The game makes no GL call. `cmake/R4nkine.cmake`
builds `src/enhanced` and the two executables, and only with `REALSPACE_R4`.

## Replacement models (`R4Renderer`)

For an entity loaded from `F-16DES.IFF`, `R4Renderer` looks for `assets/DATA/OBJECTS/F-16DES` with an extension of
`r4::assets::loadModel` (`.glb`, `.gltf`, `.obj`, `.fbx`, `.dae`, `.3ds`, `.flt`; the formats other than glTF, OBJ and OpenFlight
need Assimp in R4nkine). If the file exists, it replaces the geometry that is drawn, for all the entities (planes, ground objects,
weapons, 3D cockpit). The flight model, the hard points and the child objects stay from the IFF.

- The fit (`r4bridge::fitReplacement`, `[R4nkine] replacement_fit = true` by default): the model is put on the entity it replaces. Its
  axes: the one of the 24 turns between the axes that puts its surface nearest the surface of the entity (points on the triangles of
  the two). Its size: the length of the entity (its longest side), with one scale on the three axes. Its place: the centers of the
  bounds, then a few steps of closest points. A model already in the axes of the game and at its length within 5 % is kept as it is
  (the F-16 of `resources`). The console gives the result, for example `nose +z, up +y, side -x of the file; scale 0.6435 (length
  63.63 to 40.95)` for a F-22 in feet. About 0.5 s for a model in a Debug build, once.
- `replacement_fit = false`: the file must be in the axes of the game (x forward, y up, z lateral) and in its units (2 units for a
  meter). The loader turns it to the Z up of R4nkine; `R4Renderer` turns it back.
- OBJ: the groups `lod0`..`lodN` are the levels of detail, `usemtl glass` a tinted glass, `usemtl rgb_RRGGBB` a fixed color (the OBJ loader of
  R4nkine). `# lift <m>` in the head of the file: the airframe is lowered by lift (the old loader raised the afterburner child by lift).
- The node of a replaced entity is a `Switch`: the model of the game and the replacement. The option "ENHANCED MODELS" (`enhanced_f16_model`)
  and `[R4nkine] replacement_models` select one at once.
- The F-16 of `resources/DATA/OBJECTS` (refer to its `README.md`) is copied to `assets/DATA/OBJECTS` with the other resources.

## Creation chain

`main.cpp` gives the flight type with `SCStrike::registerType<EnhancedStrike>()` and starts on `SCMainMenu`; the gameflow and the
training menu create their flights with `SCStrike::create()`. `R4Strike::createMission` makes the `R4Mission`.

## Effects (`EnhancedStrike`)

`SCStrike` has an empty virtual hook, `afterPlaneRendered(SCPlane *, Vector3D position, int thrust)`, called after each aircraft
is drawn (`R4Strike` calls it for each actor and for the player). `EnhancedStrike` adds, for each aircraft:

- `ExhaustEffect`: thrust dependent exhaust (hot gas with Mach diamonds, afterburner plume),
- `WingVortexEffect`: condensation trails behind the wing tips while pulling G,
- `DamageSmokeEffect`: smoke and, when badly hit, fire and embers. The damage level comes from the same `system_health` values as
  the damage display.

The effects use `SCRenderer::createTexture()` and `SCRenderer::drawTriangles()` (world-space triangles, texture, alpha or additive
blending): `R4Renderer` puts them in its pass. The camera comes from `R4Renderer::viewMatrix()` and `projectionMatrix()`; the matrix of
the plane is calculated as `SCRenderer::drawModelWithChilds` does. The geometry and the procedural textures are made on the CPU at
each frame.

## Mouse orbit for the external cameras (`EnhancedOrbit`)

`SCStrike` has two empty hooks, `afterInput()` (after the keyboard and the mouse, before the simulation) and `afterCameraPlaced()`
(after the camera of the view is placed). The orbit uses them for the chase (F2), target (F7) and rotating cameras of the camera
director and for the missile camera (F8):

- the mouse position orbits the camera around the plane (screen edge = 180 degrees), no button needed,
- the mouse wheel zooms, the middle button resets the zoom,
- while orbiting, the mouse does not fly the plane.

`[Video] camera_mouse_invert_y = 0` makes mouse-down raise the camera instead of lowering it. `afterCameraPlaced()` then calls
`R4Strike::afterCameraPlaced()`: the APP step of the graph of the mission, with the camera of the frame.

## Debug keys

With the environment variable `NEOSC_DEBUG_KEYS` set, F12 steps the player's aircraft through damage stages (repaired, light
damage with smoke, heavy damage with fire). The aircraft is never destroyed, so the effects can be looked at without being shot at.

## 3D cockpit as forward view (`EnhancedStrike`)

With `[Video] cockpit = 3d` in `config.ini` the forward view and the left/right/rear looks (F1, F3, F4, F5) use the 3D virtual
cockpit with the head fixed in that direction instead of the 2D 320x200 cockpit; the mouse keeps flying the aircraft. The
explicit cockpit key still gives the free mouse look. Default is `2d`. `[Video] cockpit_fov` (default 45, the original value) sets
the vertical field of view of the 3D cockpit views; 55-65 shows more of the lower panel, especially on wide windows.

## Cockpit glass (`EnhancedStrike`)

`SCStrike` has a second empty hook, `afterCockpitSceneRendered()`, called in every cockpit view (2D and 3D cockpit) after the 3D
scene and before the 2D cockpit. `CockpitGlassEffect` draws a thin layer directly in front of the camera: a faint reflection with a
streak that follows the sun, fine dust and scratches that light up when looking towards the sun, a glare veil and halo, and impact
cracks that appear step by step with the damage level of the player aircraft.

## G-force vision (`GForceEffect`)

With `[Video] g_effects = 1` (default 0) `EnhancedStrike` draws, in `afterFrameRendered()`, in the first person views (forward,
left, right, rear and the free cockpit look) while the pilot is on board: a tunnel vision, a grey-out and a blackout that never gets
complete at high positive G, and a red-out at negative G. The G load of the player aircraft is low-passed (the body reacts slowly:
onset about 1.2 s, recovery about 0.7 s). `g_effects_threshold` (2..9, default 6) is the G load where the tunnel vision starts,
`g_effects_strength` (0..2, default 0.6) scales all effects. For testing, `NEOSC_GTEST=9` in the environment forces a G load.

The layers (grey, red, tunnel, black) are images over the window (`ScreenImage`: an overlay of R4nkine in a pass that keeps the
frame, as `R4VGA`). The tunnel is an image of 192 pixels across, made again at each frame while it shows. The grey-out is a grey
veil with alpha, not a true desaturation.

## HD textures (`R4Renderer`)

With `[Video] hd_textures = 1` the images of the models are replaced by PNG files from `./assets/hdtex/` when `R4Renderer` converts
the model (all the entities, the 3D cockpit included). The file name is the first 8 characters of the image name plus its original
size, for example `FI6PIT1_70x121.png`. The replacement may have any larger size (RGBA, mipmapped). The animated images are not
replaced. Without a matching file the original image is used. Example files for the side consoles are in `resources/hdtex` (refer
to `CREDITS.md`).

## Water splash (`WaterSplashEffect`)

With `[Video] water_splash = 1` (default 0) shots and bombs that hit open sea no longer show the land explosion sprite. Each
frame `EnhancedStrike::afterCameraPlaced()` looks for new entries in `mission->explosions`. If all four vertices of the terrain
cell below are sea (`type == 0`), the explosion is marked finished and a splash is started: a ring wave on the water, soft spray
puffs and droplets that rise, fall back and fade out (about 1.3 s). Hits at the coast keep the normal explosion. Drawing happens
in `afterPlaneRendered()` once per frame. There is no splash sound, the original impact sound is unchanged.

## End-mission question (`EndMissionPrompt`, `GameUI`)

ESC in a mission ends it at once, which is easy to hit by mistake instead of F2. `neosc_enhanced` always asks:
`EnhancedStrike::confirmEndMission()` pauses the simulation and shows a panel with the two buttons "END MISSION" and "STAY IN
COCKPIT". Mouse (own cursor, hover, click) and keys work: Enter ends the mission, ESC or N goes back. If the game menu assets
cannot be loaded the question is skipped and ESC behaves as before.

`GameUI` is a small immediate-mode UI in the look of the main menu: a panel of any size cut from the silver board of
`MAINMENU.PAK` (corners and edges from its clean margins), bevelled buttons with free text in `OPTFONT.SHP`, labels with
whole-number scaling and a cursor. It draws into a 400x250 palette picture (main menu palette), shown with `ScreenImage` over the
finished frame, with a dark layer under a menu and the cursor (an image drawn once at twice its size). `NEOSC_UI_SHEET=NAME` shows
all images of `DATA\FONTS\NAME.SHP` in the dialog (debug aid to look at the game's own UI art).

## Options screen (ALT+O, `OptionsPanel`)

ALT+O pauses the mission and opens a panel with the switches of the enhanced module:

- "Enhanced Water" (`water_splash` and `water_waves`),
- "Enhanced Terrain Textures" (`terrain_detail`),
- "Enhanced Clouds" (`cloud_shading`),
- "Enhanced Runway" (`runway_texture`),
- "Enhanced Cockpit" (`cockpit = 3d`, with the cockpit glass),
- "Enhanced Outside Camera" (`camera_mouse_orbit`, mouse orbit of the external cameras),
- "Enhanced Models" (`enhanced_f16_model`: the models of `assets/DATA/OBJECTS` and the thrust dependent exhaust flame; off = the
  models of the game and their flame),
- "MSAA Anti-Aliasing" (`msaa_on`: the post process of R4nkine at `[Video] msaa` samples, or 1; shown when `msaa` is more than 1),
- "FPS Counter" (`show_fps`).

A click flips the switch at once and writes it to `./assets/config.ini` (a copy `config.ini.bak` is made on the first save). ESC or
CLOSE leaves. The options of R4nkine are in its configuration panel (Ctrl+F11).

## Pacific Strike enhanced (`neops_enhanced`)

`src/executables/ps_enhanced` builds `neops_enhanced`: `neops_r4` (Pacific Strike on R4nkine) with an `EnhancedPSStrike :
EnhancedOrbit<R4PSStrike>`, which has the mouse orbit of the external cameras (F2 chase, F7 target, F8 missile camera). The
other effects of `EnhancedStrike` (exhaust, vortices, smoke, glass, 3D cockpit, options screen) are not in Pacific Strike. Run it
like `neops`: from a folder with `./assets/PACIFIC.DAT` and `./assets/config.ini`.

## Terrain, water, clouds, runways and cockpit metal (`R4Renderer`)

The old `EnhancedRenderer` drew these with fixed-function OpenGL. Now `R4Renderer` makes them when it makes the area (`useArea`),
from the same `[Video]` keys, and `neosc_r4` and `neops_r4` have them too. The options of ALT+O change `R4Renderer::settings()` and
call `remakeArea()`: the next frame makes the area again, and `R4Mission` takes the new nodes (`areaVersion()`).

- `terrain_detail` (1..100, "Enhanced Terrain Textures"): a grey noise that repeats every 2500 m, multiplied on the finest level of
  the terrain (`AlphaMode::MULTIPLY` of R4nkine: 2 x the color x the ground, 0.5 changes nothing). It fades in the fog.
- `water_waves` (1..100, with the splash in "Enhanced Water"): two layers of a ridged noise (every 1500 m, scales 1 and 1.7) that
  drift (`Material::uvScroll`) on the water without a texture, weaker near the shore and gone from 8 to 30 km (`fadeStart`,
  `fadeEnd`).
- `cloud_shading` (1..100, the contrast, "Enhanced Clouds"): the puffs lit by the light of the objects (bright tops, grey-blue
  undersides), and 3 soft sprites on each puff, facing the camera up to 70 km. The puffs of a cloud are not sorted.
- `runway_texture` (128..4096, the size of a tile, "Enhanced Runway"): each tile of the runways made again at this size from its
  palette pixels (smoothed when it is noisy asphalt, a grain of three sizes and a speckle), a material for each tile; the flat
  painted markings under a grain of worn paint mapped on the ground (128 m). A hole of a tile takes the color of the triangle.
- `cockpit_metal` (`config.ini` only, with `cockpit = 3d`): a brushed metal multiplied on the flat colored faces of the model of the
  3D cockpit (`R4Renderer::metalDetail`; the model is converted again). Pacific Strike cockpits are not affected.

`texture_filter` is replaced by `texture_mipmaps` and `anisotropy` of `[R4nkine]`.

These need R4nkine from its commit d213110 (`AlphaMode::MULTIPLY`, `uvScroll`, `fadeStart`, `fadeEnd`).
