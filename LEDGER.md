# Project Ledger

## Updates for Requirements Implementation
* **Shading Model**: Upgraded from Gouraud (vertex-based) to Blinn-Phong (fragment-based) lighting for improved photorealism.
* **Lighting**: Added a secondary Point Light source with attenuation and configurable position/color via ImGui.
* **Atmosphere**: Implemented global linear Fog effect, adjustable via ImGui.
* **Visuals**: Added Texture Mapping support to shaders.
* **Animation**: Implemented automatic camera rotation (Presentation Mode) triggered by 'P' key or ImGui.
* **UI**: Expanded ImGui controls to include Light settings, Fog toggle, and Animation toggle.
* **Flashlight (Spotlight):** Added `calcSpotLight` to fragment shader and connected uniforms in `main.cpp`. The flashlight moves with the camera. (Requirement: Spot light source).
* **Object Animation:** Added `isSpinning` flag to `SceneObject` struct and rotation logic in the render loop to satisfy "animation of components" requirement.
* **Refinement:** Unified lighting logic (Dir, Point, Spot) in fragment shader.
* **Lighting Tweaks:** Increased global `ambientStrength` to 0.5f and significantly reduced attenuation constants in shaders to make lights brighter and reach further. Added a brightness multiplier to the flashlight.
* **Controls:** Implemented "Slow Move" functionality. Pressing `CTRL` now significantly reduces camera movement speed.
* **Rainbow Mode:** Added "Rainbow" toggle checkboxes in ImGui for both Sun and Lamp lights, cycling their colors over time.
* **Transform Gizmo:** Added `drawGizmo` function using a dedicated line-drawing pass (Solid Color shader mode). X(Red), Y(Green), and Z(Blue) axes now appear on the selected object in Edit Mode.
* **Transform Tools (Hotkeys):** Implemented Blender-style transformation modes triggered by `G` (Move), `R` (Rotate), and `S` (Scale) while in Edit Mode (TAB).
* **Interactive Editing:** Mouse movement while in a transform mode modifies the selected object's Position, Rotation, or Scale. Left Click confirms the action.
* **Shader Updates:** Added `isUnlit` uniform to Fragment Shader to support rendering pure colored lines (Axes) without lighting calculations.
* **Fixes**: Re-implemented the `M` key for render mode toggling. Fixed scaling limits to allow objects to be scaled down to 0.01.
* **Scene Management**: Implemented `saveScene` and `loadScene` to persist object layouts to `scene.txt`. Added a resource cache (`loadedModels` map) to handle efficient model loading.
* **Black Object Fix**: Added `initDefaultTexture()` to generate a 1x1 white texture. This texture is bound to Unit 0 before drawing any object. If the object lacks a texture (like the Cube), it uses this white texture, allowing lighting to interact with the object's material color instead of rendering black.
* **Raycast Selection:** Implemented `selectObjectByRay`. Clicking an object in Edit Mode now selects it by performing a Ray-Sphere intersection test (using a default radius of 1.5 units).
* **Visual Grid:** Added `initGrid` and `drawGrid` to render a 40x40 unit grid on the XZ plane for better spatial reference.
* **Context Menu:** Implemented a Right-Click context menu for selected objects using `ImGui::OpenPopup` and `ImGui::BeginPopup`. Options include Reset Rotation, Reset Scale, and Delete.
* **Input Improvements:** Added `mouseButtonCallback`. This fixes the "drag to confirm" bug by handling click events properly. A simple Left Click now instantly confirms transformations.
* **Interface Split:** Separated the ImGui interface into two distinct windows: "Global Settings" and "Scene Objects" as requested.* **Shortcut Help Overlay:** Implemented a full-screen, translucent overlay triggered by `CTRL + SHIFT + /`. It lists all available keyboard shortcuts and current controls.
* **Selection Outline:** Added an orange outline effect to the currently selected object. This is achieved using the "Inverted Hull" technique (drawing the object a second time, culled front faces, expanded along normals).
* **Fixes**: Corrected the Raycast Selection logic. It now uses the dynamic window size (fixing offset bugs on resize) and checks for a hit sphere raised by 1.0 unit (fixing issues where clicking the top of a model failed).* **Precision Selection:** Implemented `rayBoxIntersection` in Model Space. The click ray is now transformed by the inverse model matrix of each object and tested against a unit AABB (-1 to +1). This ensures selection is "skin-tight" regardless of object rotation or scale, fixing the issue of selecting objects from "too far".
* **Visual Improvements:** Reduced `outlineThickness` uniform from `0.05f` to `0.015f` in the render loop, making the selection highlight a subtle rim instead of a thick shell.
* **UI Polish:** Removed `SetWindowFontScale` calls in the Help Overlay. The text now renders at its native sharp resolution and proper size.* **Precise Selection:** Replaced bounding-box selection with `rayTriangleIntersection` (Möller–Trumbore) logic. The code now iterates through every triangle of every mesh in an object to determine if the cursor is strictly over the geometry. This eliminates selection errors where clicking empty space near an object would select it.
* **Visual Polish:** Reduced `outlineThickness` to `0.005f` and forced `glCullFace(GL_FRONT)` during the outline pass. This ensures the outline is drawn as a very thin, back-face shell, preventing it from coloring the entire object orange.
* **Object Importer:** Added a dedicated "Import Object" section at the top of the interface. Users can input a model path (e.g., `objects/stall.obj`) and optionally a texture path to load external assets.
* **Material Support:** Added `useSolidColor` and `customTextureID` properties to `SceneObject`. Objects can now be rendered with a solid color (via `objectColor` shader uniform) or a custom loaded texture, toggled via the interface.
* **UI Reorganization:** Collapsed the old "Spawner" into a header, moved the Importer to the top, and added a "Show Grid" checkbox to Global Settings.
* **Startup:** The scene now initializes as empty (no default Nanosuit/Cube), and the selection state starts at `-1` (nothing selected).- Deselected all objects at startup and cleared the initial scene.
* Fixed selection outline rendering by enabling GL_CULL_FACE.
* Replaced AABB selection with precise Ray-Triangle Intersection (Möller-Trumbore).
* Implemented full Shadow Mapping (Depth FBO + Shadow Pass).
* Updated GUI: Added Object/Texture Importer, moved Spawner to top, added Grid toggle.* **Camera & Resize:** Fixed camera stretching and aspect ratio issues by querying `glfwGetFramebufferSize` dynamically in the render loop.
* **Selection:** Fixed "inverted" selection bug by synchronizing the Projection Matrix used in Ray Casting with the actual window dimensions. Kept precise Ray-Triangle intersection.
* **UI:** Restored Context Menu functionality (Reset Pos/Rot/Scale) and fixed the issue where the menu would not close on outside click.
* **Rendering:** Implemented Stencil Buffer outlining to create a clean, thin border that does not overlap the object body.
* **Fixes:** Added the missing global variable `showObjContextMenu` which was causing a compilation error.
* **Logic:** Corrected the ImGui popup logic to immediately reset the boolean flag (`showObjContextMenu = false`) after triggering the popup, preventing the context menu from being unresponsive or flickering.
* **Environment:** Expanded the World Grid size from 20 to 100.
* **Skybox:** Implemented a Procedural Skybox Shader (`skybox.vert`, `skybox.frag`) to simulate the sky without needing external textures.
* **Day/Night Cycle:** Implemented an automated cycle that updates the Sun's position, Sky color gradients, global light color, and fog color based on a "Time of Day" variable. Added ImGui controls for Time and Cycle Speed.