# BLACK BOX RENDER User Guide

Version 0.4 for 3ds Max 2018 - 2027. [한국어](GUIDE.ko.md)

BLACK BOX RENDER is a GI renderer for 3ds Max 2018 to 2027. It renders on an NVIDIA RTX graphics card (driver 555 or newer), or on the CPU when no supported card is available.


## Rendering

![](../installer/guide_img/w_main.jpg)

*The render window: the render buttons and the view choice on top, the image in the middle, and the Post, Lights, Channels, Masks, Save and Settings tabs on the right.*

![](../installer/guide_img/p_render.png)

*Render Setup &gt; Renderer, with every rollout open.*

1. In Render Setup (F10), set Renderer to <b>BLACK BOX RENDER</b>.
2. Press Render. The BLACK BOX RENDER render window opens and renders in <b>real time</b> on the GPU. Move objects, change materials and lights, or orbit the view, and the image follows.
3. Press <b>Final Render</b> in the BLACK BOX RENDER window for the full quality image. It stops by itself when noise reaches the limit (15% by default), then AI denoise is applied.

<b>Clear Render</b> in the render window removes the previous render from the window, with its channels and messages. The scene and settings stay.

Animation ranges, renders with Save File on, scripted and network renders always use the final render. To make the 3ds Max Render button start the final render too, change <b>Render Button</b> in Render Setup &gt; Renderer.


## Render size

Above the image, choose an <b>Aspect</b> that AI image and video tools accept (1:1, 16:9, 9:16, 4:3, 3:4, 3:2, 2:3, 5:4, 4:5, 21:9, 9:21) and the <b>Longest Side</b>, or type a size. The 3ds Max Render Setup window changes to the same size. <b>Real-time Size</b> limits only the real-time image, so it stays fast.

Post corrections and denoise also apply to the real-time image. Lights, Channels and Save work on the finished final render.

<b>Stop</b> ends a final render early: what has been rendered so far is denoised and shown as the final image, with its channels. Nothing is saved automatically. Turning <b>Real-time</b> off does the same with the real-time image. Starting the real-time render from the BLACK BOX RENDER window does not open the 3ds Max render window.


## Camera exposure

By default the render uses the ISO, shutter and f-stop of the scene camera. If the view has no camera with these values, the Physical Camera Exposure Control of the scene is used, or auto exposure. Auto, Manual (EV) and your own ISO, f-stop and shutter are available in Render Setup. BLACK BOX RENDER tells you by how much to change the EV when the image is far too dark or bright.


## Interface language

BLACK BOX RENDER opens in Korean. Press <b>EN</b> at the top of the render window, or <b>English / 한국어</b> in Render Setup &gt; Renderer, to switch everything to English. <b>Show the Render Window</b> above it brings the render window to the front. Press it again to go back. The choice is kept for the next start. MAXScript names and saved file, channel and layer names are always English.


## BlackBoxCamera

![](../installer/guide_img/r_cam.jpg)

*From left: default, depth of field on, orthographic.*

![](../installer/guide_img/p_cam.png)

*The BlackBoxCamera panel.*

Create it under Cameras &gt; BLACK BOX RENDER, or press <b>Match Current View</b> to take over the view you are looking at.

| Option | What it does |
|---|---|
| **Type** | Perspective, or Orthographic for an isometric or elevation view without distortion. The Iso, Top, Front and Side buttons set the direction; click again for the next side. |
| **Keep verticals straight** | Walls stay vertical even when the camera looks up or down. Amount sets how much is corrected. |
| **Shift Up % / Shift Right %** | Moves the picture without turning the camera, like a shift lens. |
| **Depth of field** | Blurs what is in front of and behind the focus. Focus on the target, a distance or an object, or press Click Focus in View and click a surface. |
| **Blur By** | f-stop works like a real lens. Blur size sets the blur directly as a percentage of the picture width. |
| **Blades** | 0 gives round blur; 5 to 9 gives polygons. |
| **Exposure** | ISO, f-stop and shutter of this camera. |
| **Clipping** | Cuts away what is nearer or farther, for example a wall in front of the camera. |


## BlackBoxScatter

![](../installer/guide_img/p_scatter.png)

*The BlackBoxScatter panel.*

1. Create a BlackBoxScatter helper.
2. Under <b>1. Surfaces to cover</b>, pick the ground. Under <b>2. Objects to scatter</b>, pick trees, grass or stones. Groups and linked parts stay together. Lights can be scattered too, alone or inside a group (a street lamp with its pole): area, disk, sphere, cylinder, spot and IES lights are copied to every place in the render.
3. Set the number, size, turn and slope. <b>Mix</b> sets how many of each object.

A density map, splines or objects can limit the area, and other splines keep it clear. Copies use almost no extra memory, so hundreds of thousands are fine. <b>Make Real Objects</b> turns them into normal instances.

- <b>Stretch Min / Max</b> changes only the height of each copy. <b>Sizes</b> gives each object in the list its own size, for example 1, 2, 0.5.
- <b>Limit the height</b> scatters only between the Lowest and Highest levels.
- <b>Pattern: Placed</b> keeps the exact places of a converted Forest Pack object. Choose another pattern to scatter again with the settings of the panel.
- <b>Show As: Full</b> shows the real shapes in the viewport. Lower Show Max if the view gets slow.
- <b>Groups</b>: with several objects, turn on Group by object to gather each kind in irregular patches. Set the patch size, uneven edge, blend and empty part. <b>Group Shape</b> makes Patches, Clouds or Stripes, <b>Noise Size</b> sets the size of the bumps on the border, and <b>Soft Border</b> mixes neighbors inside that distance from the border.
- <b>Cutting</b>: Cut at the surface edge trims every copy exactly at the border of the covered spline or open surface, so nothing sticks out. Cut at the areas in Where does the same for the closed splines and objects there. The cut follows the border as seen from above, and the cut ends stay open.
- <b>Amounts and empty places</b>: the list under 2. Objects to scatter shows the share of each object in %. Pick a line and set <b>Selected Amount</b>, or type all amounts in <b>Mix</b>. <b>Add an empty slot</b> puts an empty entry in the list with its own amount: its share of the places stays bare. With Groups on, the empty places gather into bare patches between the objects. Removing an object from the list removes its amount too.
- <b>Click to select</b>: clicking any scattered object in the viewport selects its BlackBoxScatter.
- <b>Pattern</b>: Random, Rows, Grid, Staggered, Zigzag, Hexagons, Honeycomb, Irregular, Clumps, Rings, Spiral, Waves and Along splines. The picture in the panel shows the chosen pattern. Click it, or <b>Choose by Picture...</b>, to pick from pictures. Gap X and Gap Y set the spacing, Angle ° turns the pattern, Scatter % loosens it, and Pattern Shape sets the height of zigzags and waves, how uneven Irregular is and the size of clumps. Rings and Spiral are centered on the BlackBoxScatter icon.
- <b>Along Splines</b>: with the pattern Along splines, the objects stand in a line on the splines of the Along Splines rollout. Spacing sets the gap, Side Offset moves the line sideways and Side Spread widens it. Direction: Follow the spline points each object along the spline, Keep as it is leaves it unturned, and Turn as in Variation uses the Turn settings. Drop onto the surfaces puts the objects on the listed surfaces under the spline. A surface is not needed for this pattern.
- <b>Overlap %</b>: with No overlapping on, sets how far two objects may reach into each other. 0 keeps them from touching.
- <b>Turn By</b>: Any angle turns freely within Turn ° ±. Steps turns in steps of Step °, for example 90. Listed angles picks one of the angles you type, for example 0, 90, 180, 270.
- <b>Near the Edges</b>: changes the size and the amount within Distance from the edge of the surface or of the areas in Where. Size x below 1 shrinks the objects toward the edge and above 1 grows them. Amount % below 100 thins them toward the edge and above 100 makes them denser. On patterns with fixed places, an amount above 100 thins the inside instead.


### Fur and Grass

Leave the list of objects to scatter empty and turn on <b>Make strands here</b> in the <b>Fur and Grass</b> rollout. BlackBoxScatter then builds a few strand shapes itself and scatters them over the surfaces like objects, so Amount, Pattern, Where, the density map and the other settings all work on them. For fur all around an object, set Follow Slope to 1 and Slope Max to 180. For a lawn, pick the ground and use a flat blade.

| Option | What it does |
|---|---|
| **Length / Thickness** | Size of one strand, in scene units |
| **Taper** | How much thinner the tip is. 1 ends in a point |
| **Gravity** | How far the strands hang down. They bend toward the ground wherever they grow, also on walls and on the underside of an object. A negative value makes them stand up |
| **Lean** | How far each strand leans away from straight up, each in its own direction |
| **Curl °** | Winds the strand into a curl by this angle |
| **Length Var % / Thick Var % / Gravity Var %** | How different the strands are from each other |
| **Segments** | Pieces along one strand. More gives a smoother bend and more triangles |
| **Strand** | Flat blade for grass and leaves, or a round strand with 3, 4 or 6 sides |
| **Shapes** | How many different strands are made. The scatter picks among them at random |
| **Material** | Material of the strands. Without one they take the color of the BlackBoxScatter. The V coordinate runs from the root (0) to the tip (1), so a gradient map colors a strand along its length |

The number of strands is the Amount of the scatter. <b>Make Real Objects</b> also works on strands, up to 5,000 of them.


## BlackBoxDecal

![](../installer/guide_img/p_decal.png)

*The BlackBoxDecal panel.*

1. Under Create &gt; Geometry &gt; BLACK BOX RENDER, choose BlackBoxDecal and drag on a surface. It turns to face the surface. <b>Place on Surface</b> moves it to another place you click.
2. Choose a material, or press <b>Load PBR Maps...</b>. You can also assign a material from the Material Editor. To edit the material of the decal, drag its material button into the Material Editor, or press <b>Show in Material Editor</b>: the editor then shows the same material, not a copy. Without a material, Color and Color Map are used.
3. A <b>Mask Map</b> cuts the shape: white shows, black hides. It works with materials and with plain colors.
4. Where decals overlap, the higher <b>Order</b> is on top.

- <b>Use displacement</b> raises the surface with the Displacement map of the material.
- <b>Bend °</b> wraps the decal around columns and other round shapes.
- <b>Depth</b> is how far it reaches from the surface. Under <b>Where</b> you can limit it to some objects, or with <b>Leave out the objects in the list</b> keep it off them.
- The viewport shows only the frame. The picture appears in real-time and final renders.


## BlackBoxClip

![](../installer/guide_img/p_clip.png)

*The BlackBoxClip panel.*

Create it under Create &gt; Geometry &gt; BLACK BOX RENDER. It cuts objects open, and the cut faces are closed. Use the box, or add one or more closed objects under <b>Cut with these objects</b>; those objects are then not rendered. To turn objects into a clip in one step, select them and run <b>Objects to Clip</b> (Customize User Interface, category BLACK BOX RENDER).

Assign a material to the BlackBoxClip in the Material Editor, or choose one under <b>Cut Faces</b>. Both are the same material (an instance), so later changes show in both places. After <b>Remove Material</b>, each cut face uses the material of its own object. <b>Objects to Cut</b> limits the cut to some objects.


## Displacement

Put a map in <b>Height Map</b> of the Displacement rollout in BlackBoxMtl; Load PBR Maps does this for you. <b>Show / Hide in Viewport</b> adds a Displace modifier that is used only in the viewport, so you can see the shape while you work. It is coarser than the render. Turn off Edged Faces (F4) to see it clearly. Press the button again to remove it.

<b>Detail</b>. The map is used as it is until you change these values; they work on any height map.

- <b>Detail Size</b> is the smallest shape that is built, in mm. Lines and edges get it first, flat areas stay coarse. 0 is automatic. Set it to about a third of the thinnest line you want to see; smaller values take more memory. If it is too small for a large object, the Log says so.
- <b>Line Width</b> (mm) widens (above 0) or narrows (below 0) the dark lines of the map, such as tile joints and grooves. The pattern on the tiles stays the same.
- <b>Line Sharpness</b> makes the walls of lines and edges steeper.
- <b>Fine Pattern x</b> is the strength of the small pattern: 0 leaves only lines and large shapes, 1 is the map as it is.
- <b>Pattern Size</b> (mm) decides what counts as small pattern. If Fine Pattern has little effect, raise it. Line Sharpness works over the same distance.
- <b>Low / High</b> uses only this gray range of the map: below Low is fully down, above High is fully up.
- The viewport display shows only the height, not these values.


## HDRI and sky in BlackBoxSun

![](../installer/guide_img/r_sun.jpg)

*Sun altitude 60°, 25° and 6°. A lower sun gives longer shadows and warmer light.*

![](../installer/guide_img/p_sun.png)

*The BlackBoxSun panel.*

Leave the HDRI file empty and BLACK BOX RENDER makes a sky to match the sun. Choose an HDRI and BLACK BOX RENDER looks for the sun in the picture, moves the sun there and sets its color and strength. <b>Rotation °</b> turns the picture and the sun together. If the picture has no clear sun, no sun light is added. You can also place the sun yourself.

| Option | What it does |
|---|---|
| **Exposure EV** | +1 makes the HDRI twice as bright. |
| **Gamma** | Midtone contrast of the HDRI |
| **Color / Hue ° / Saturation** | Tints, shifts or strengthens the colors |
| **Blur °** | Softens the picture, for a blurred background or softer light |


## Light list and light layers

![](../installer/guide_img/w_lights.png)

*The Lights tab of the render window.*

The <b>Lights</b> tab lists every light in the scene as soon as Real-time or a final render starts; instances share one row, named by the part their names have in common (CoronaLight001, 002 and 003 become CoronaLight x3). The row goes into a light mix layer as one light. Turn each light on or off and change its brightness and color without rendering again. <b>S</b> shows one light alone.

Every light is rendered separately, so switching a light or a layer on or off shows at once, in Real-time and after a render. Only when graphics card memory is low does Real-time render again. If the lights that remain are very dim, for example after the sky is turned off, press <b>Match Exposure</b> to see them and <b>Restore Exposure</b> to go back.

The light selected in 3ds Max has an orange name in the list, also when only one of its instances is selected. The arrow next to a name selects that light and all its instances in 3ds Max. <b>HDR</b> marks a light or environment that uses an HDRI. The color box shows the color of the light as it is in the scene.

1. Check some lights and press <b>New Layer from Checked</b>.
2. Make more layers for other moods, such as day, evening and accent. A light can be in several layers.
3. Turn layers on and off to compare. Add Checked and Remove Checked change what a layer holds; you can also right-click a light.

The settings are saved with the 3ds Max scene and used by the next render and by saved files. If one light is in several layers, it is on when at least one of them is on.

Click a layer to pick it. Its lights are shown in green in the list, and BLACK BOX RENDER lights of that layer are drawn in green in the 3ds Max views, so you can see at once which lights belong to it. The green goes away when the render window is closed.


## AI Render

After the final render, press <b>AI Render</b>. The window changes to nodes, and the rendered image with your Post corrections is already in the <b>Source Image</b> node.

1. Open <b>AI Accounts</b>. Enter your own Google API key, or log in to Higgsfield in the browser. The key and login are encrypted for your Windows account and stay on this computer.
2. Choose a mood, write a direction, or add reference images.
3. Choose the service and model in the AI node and press <b>Create Image</b>. The Higgsfield button shows the estimated credits first.
4. In the result, compare with the source, draw or paint over a part to change only that part, save a PSD, or use it as the new source.

The <b>Video</b> tab turns the image into a short video. Creating sends the source, references and text to the service you chose, and the cost is charged to your own account. Cancelling does not always refund a job that has started.

To delete results, right-click an image in the Results list and choose <b>Delete Selected</b> or <b>Delete All Results...</b>. Ctrl or Shift + click selects several, and the Del key works too. The files go to the Recycle Bin. Images you delete in the folder also disappear from the list.


## Reading lights in the viewport

In the views a BLACK BOX RENDER light shows only its shape and an arrow for its direction. Turn on <b>Show size and angle in views</b> under Shape and Visibility to also see the strength and the spread: at Directional 0 the light fills the whole 180° in front of it, and the higher Directional is, the narrower the beam. The length shows the strength and the lines take the color of the light. With an IES file, the light shows the shape of that file at the light itself; set how large it is drawn with <b>IES View Size cm</b> (30 by default). It does not change the light.

Five <b>IES files</b> for interiors come with the renderer, and <b>Choose IES File...</b> opens their folder first: <b>Spot 15</b> (narrow accent spot), <b>Downlight 36</b> (general downlight), <b>Flood 60</b> (wide downlight), <b>Scallop</b> (draws arcs on a near wall) and <b>Wall Up Down</b> (a wall light with a beam up and a beam down). They are computed shapes, not measurements of a real product. Use the file from the maker when you need the exact light of a real fixture.


## A different background

![](../installer/guide_img/p_light_dome.png)

*BlackBoxLight with Shape set to Dome: the Background rollout appears.*

<b>HDRI in a dome light</b>: set Shape to Dome in BlackBoxLight, click Texture and choose BlackBoxBitmap. A file window opens at once. The image you choose is set to spherical 360° mapping, and a dome whose values you have not changed is set to intensity 1 so it shines as bright as the image.

Light the scene with an HDRI and show something else behind it. Open <b>Background</b> in BlackBoxSun, or in a BlackBoxLight set to Dome.

| Option | What it does |
|---|---|
| **Same as lighting** | The camera sees the HDRI or sky that lights the scene. |
| **Another HDRI** | Shows another picture behind the scene. Its brightness is matched to the lighting; change it with Exposure EV and turn it with Rotation °. |
| **Color** | Shows this color, whatever the exposure is. Tone mapping and other post corrections still apply to it. |

Only what the camera sees directly or through clear glass changes. The light, the reflections and the exposure stay the same.


## Aiming a light

![](../installer/guide_img/r_light.jpg)

*One rectangle light. From left: default, Directional at 0.85 (the light is gathered forward), color temperature 2800 K.*

![](../installer/guide_img/p_light.png)

*The BlackBoxLight panel (Shape: Rectangle).*

Rectangle, disk and sphere lights and BlackBoxSun can have a target. Move the target and the light turns to it. The sun shines from its icon toward the target. The panel shows only the options that the chosen light shape uses.

| Option | What it does |
|---|---|
| **Add Target / Remove Target** | Adds a target on the surface in front of the light, or removes it. The light keeps its direction. |
| **Select Target** | Selects the target, so you can move it or use the 3ds Max Align tool on it. |
| **Click Where to Aim** | Click a surface in the viewport and the light points at that spot. |
| **Aim at Object...** | Click an object and the light points at its center. It keeps pointing there when you move the object or the light. |

To aim several lights at once, select them and run <b>Aim Lights at Object</b> (Customize User Interface, category BLACK BOX RENDER).


## Materials: BlackBoxMtl

<b>BlackBoxMtl</b> is the one material for every surface: matte and glossy paint, metal, glass, coated surfaces, wax and skin, cloth, glowing surfaces. Its rollouts are Basic, PBR Maps and Quick Maps, Randomize, Subsurface Scattering, Transparency and Glass, Translucency, Coat / Sheen / Anisotropy, Bump, Displacement, Emission, Global Illumination and Layered Materials.

![](../installer/guide_img/r_mtl.jpg)

*All made with BlackBoxMtl. From left: matte, glossy, metal (gold), glass, coat (car paint), subsurface scattering (wax).*

![](../installer/guide_img/r_rough.jpg)

*Roughness 0, 0.15, 0.3, 0.6 and 1. Higher values blur the reflection.*

![](../installer/guide_img/r_metal.jpg)

*The same roughness values with Metalness at 1.*

![](../installer/guide_img/p_mtl.png)

*BlackBoxMtl in the Material Editor, with every rollout open.*


## Quick PBR materials

1. Open a BlackBoxMtl and press <b>Load PBR Maps...</b>.
2. Pick any one image of the set. BLACK BOX RENDER reads the file names, finds the other maps in the same folder, and puts each one in its slot.
3. Set <b>Repeat U / V</b> and <b>Map Angle °</b> once; all maps follow. If the object has no UVs, set Projection to <b>Triplanar</b>.

Recognized maps: color, roughness or glossiness, metalness, normal (OpenGL and DirectX), height, AO, opacity, emission, specular, SSS, and packed ORM/ARM. To replace the material later, load another set into the same BlackBoxMtl; the repeat settings stay.

<b>PBR Material from Files</b> (Customize User Interface, category BLACK BOX RENDER) does the same for the selected objects in one step.


## Smart maps

![](../installer/guide_img/p_ao.png)

*BlackBoxAO.*

![](../installer/guide_img/p_dirt.png)

*BlackBoxDirt.*

![](../installer/guide_img/p_colorcorrect.png)

*BlackBoxColorCorrect.*

![](../installer/guide_img/p_uvrandom.png)

*BlackBoxUVRandom.*

![](../installer/guide_img/p_autotile.png)

*BlackBoxAutoTile.*

![](../installer/guide_img/r_autotile.jpg)

*The same map repeated as it is (left) and through BlackBoxAutoTile (right).*

<b>BlackBoxAutoTile</b> hides the repeat of a tiling map. Pieces of the map are laid at random places and turns, and <b>Edge Softness</b> sets how far their edges fade into each other. With <b>All directions XYZ</b> no UVs are needed: a flat object is covered on its own plane and a solid object from every side, and <b>Map Size</b> is the size of one repeat. <b>UV coordinates</b> follows the mapping of the object instead. Put it between the bitmap and the material slot; it works for color, roughness, bump and normal maps. Each point reads the map up to three times (nine with All directions XYZ), so it renders a little slower than a plain map.

![](../installer/guide_img/p_multitex.png)

*BlackBoxMultiTex.*

BlackBoxMultiTex holds up to ten colors or maps and gives each object, element or tile one of them. <b>Use</b> chooses between all checked slots and one slot only, so you can try a single color or map without unchecking the others.

The <b>AO</b>, <b>Dirt</b>, <b>Edge Wear</b> and <b>Color Correct</b> buttons in BlackBoxMtl add the map on top of the current color map. Press again to remove it.

| Option | What it does |
|---|---|
| **BlackBoxAO** | Ambient occlusion: one color in corners, another in open areas. |
| **BlackBoxDirt** | Dirt in corners or wear on edges, broken up by noise so it looks natural. |
| **BlackBoxColorCorrect** | Hue, saturation, brightness, contrast, gamma, tint, invert, and single-channel output. |
| **BlackBoxUVRandom** | Shifts, rotates, scales and flips a map differently per object, element, material ID or texture repeat. Shift U and Shift V are set separately. |
| **BlackBoxAutoTile** | Lays pieces of a map at random places and turns with soft edges, so a tiling map no longer shows its repeat. Works without UVs from every side. |
| **BlackBoxMultiTex** | Picks one of up to 10 images or colors at random, with random hue, saturation, brightness and gamma. |
| **BlackBoxNoise** | The same pattern as the 3ds Max Noise map (Regular, Fractal, Turbulence), calculated at every point of the surface, so it needs no UVs and never gets blurry up close. |
| **BlackBoxGradient** | Up to 16 colors along a line, circle, box and other shapes, or along another map. It gives the same picture as the 3ds Max Gradient and Gradient Ramp maps. |
| **BlackBoxSmoke** | The same pattern as the 3ds Max Smoke map, for water ripples, smoke and stains. Put it in Bump of a glass or water material for waves. Needs no UVs. |
| **BlackBoxMix** | Stacks up to 8 maps or colors. Each layer has its own map or color, mask, amount and one of 16 blend modes, and can use the transparency of its image. Works in every map slot, also Bump and Normal. |
| **Randomize (in BlackBoxMtl)** | Applies the same random shift to every map in the material, so color, roughness and normal stay aligned. |
| **SSS (in BlackBoxMtl)** | Skin, wax, milk, marble. Start from the Quick Mtl presets. Radius is in millimeters. |

AO, randomization and SSS appear in renders and in the material preview. The viewport shows only the source image.


## BlackBoxBitmap

![](../installer/guide_img/p_bitmap.png)

*BlackBoxBitmap, with every rollout open.*

An image map that knows where it is plugged in. Find it in the Material/Map Browser under Maps &gt; BLACK BOX RENDER.

- In a color slot the image is read as sRGB color. In <b>Normal</b> it is read linear. In roughness, bump, displacement and other value slots it is read linear and gray, so you do not need to set the gamma yourself. The line under <b>View Image</b> shows how it was read; Gamma and Gray can override it.
- A cut-out image (a PNG or TGA with transparent areas) in an <b>Opacity</b> slot is read by its alpha, so leaves and people cards cut out without any setting. To use the color of such an image as the mask instead, set <b>Use Channel</b> to Luminance.
- <b>Image</b> opens a file window with a <b>Bookmarks</b> menu next to Open. Add the folder you are in, jump to a bookmarked folder, or remove it. The HDRI, IES and PBR map file windows have the same menu and share the bookmarks.
- <b>Tiling and Rotation</b>: repeat, offset, W rotation, map channel and mirror. The repeat and angle of BlackBoxMtl set these for every BlackBoxBitmap in the material.
- <b>Random Placement and Color</b>: with Vary By set to an object, element or polygon, each piece gets its own shift, rotation within ± the angle you enter, size and flip. Vary Hue, Vary Sat and Vary Bright change the color of each piece.
- <b>Color Correction</b> and <b>Levels</b> change hue, saturation, brightness, contrast, gamma, tint and the black and white points. <b>Invert</b> flips the image. For a curve, turn on Enable Color Map in the Output rollout.
- The viewport shows the final image with tiling and color correction. To see a roughness or bump map, press Show Shaded Material in Viewport on that map. Random placement and random color appear only in renders.
- <b>Exposure EV</b> makes the image brighter or darker in stops: +1 doubles the light, -1 halves it. Use it to set the brightness of an HDRI in BlackBoxSun, a dome light or the environment.
- <b>Use As</b>: choose Environment (360°) when the picture is an HDRI for a dome light or the sky. <b>Crop Start</b> and <b>Crop Size</b> use only part of the image. Turn off <b>Repeat in U</b> or <b>Repeat in V</b> to show the image once.
- Drag a BlackBoxBitmap from the Material Editor onto Texture in BlackBoxLight, or onto <b>HDRI Map</b> or the <b>Choose HDRI...</b> button in BlackBoxSun and the Background rollout, and choose Instance. The light and the Material Editor then share one map, so a change to its exposure or rotation shows in the light too. A map in HDRI Map is used instead of the HDRI file.


## BlackBoxRaySwitch: a different material for each kind of ray

![](../installer/guide_img/p_raysw.png)

*BlackBoxRaySwitch.*

Find it in the Material/Map Browser under Materials &gt; BLACK BOX RENDER. Empty slots use the Camera material.

| Option | What it does |
|---|---|
| **Camera** | What the camera sees directly. |
| **GI / Shadow** | The light the object bounces onto other surfaces, and the shadow it casts. A gray GI material keeps a red sofa from tinting the walls. |
| **Reflection** | How the object looks in mirrors and shiny surfaces. |
| **Refraction** | How the object looks through glass and water. |


## BlackBoxMatte: shadows on a transparent floor

![](../installer/guide_img/p_matte.png)

*BlackBoxMatte.*

Put it on a floor or wall that stands in for a photo or a background plate. The camera sees the background through it and only the shadows that fall on it; the alpha is empty everywhere else, so you can composite the render over a photo.

| Option | What it does |
|---|---|
| **Shadow** | How dark the shadows are. 0 hides them. |
| **Color** | The color used for the light it bounces onto other objects and for its look in reflections. |


## Less color bleeding

Strongly colored materials tint the walls and floor next to them. <b>GI Desaturate %</b> in Render Setup (BLACK BOX RENDER Quality) takes saturation out of the light that bounces off them; what the camera sees keeps its full color. The default is 70%. Set 0 for physically exact light. A V-Ray or Corona scene converted with Convert Scene gets the value of its old renderer (0 in most scenes), so the colors match. To keep one strong material from tinting the room, lower <b>Color Bleed</b> in that BlackBoxMtl instead.


## Faster interiors: GI Cache

<b>GI Cache</b> in Render Setup (BLACK BOX RENDER Quality) is on by default. Before the render it calculates the light that bounces between surfaces once and stores it; the render then reuses it for the second and later bounces. Interiors lit through windows reach the same noise level about three times sooner, and the brightness stays the same. Turn it off for an exact reference render. It is not used in real-time, and not when several frames are rendered without Animation GI.


## More or less bounced light from one material

Open <b>Global Illumination (GI)</b> in BlackBoxMtl. 1 is physically correct for both values. Light that comes straight from a light, and Emission, do not change.

| Option | What it does |
|---|---|
| **Give GI** | How much light this material bounces or passes onto other objects. Raise it when a lit sign or lampshade should brighten the wall around it. The material itself keeps about the same brightness. |
| **Receive GI** | How much bounced light lights this material. Raise it to brighten a dark wall, lower it to keep bounced light off. |
| **Color Bleed** | How much of this material's color goes into the light it bounces onto other objects. 1 follows GI Desaturate in Render Setup, 0 bounces gray light only, so a red sofa or a green wall no longer tints the room. The material itself looks the same. |

Dark surfaces reflect very little, so a black wall may need 10 to 30. High values also make noise easier to see.


## Animation without flicker

Open <b>Animation</b> in Render Setup. The first line shows the frame range and frame rate set in 3ds Max; click it to copy the range into From Frame and To Frame, or type your own frames. Choose a folder, a file name and a format (png, jpg, tif, exr and so on), then press <b>Render Animation</b>. Frames are saved as name0000, name0001 and so on.

With <b>Calculate GI first</b> on, the bounced light is calculated before any frame is rendered: the camera is moved along its path in steps of <b>GI Every N Frames</b> (2 or 3 is a good value), up to the last frame, and only the GI is calculated, without making pictures. Frames where the camera does not move are calculated once. Every frame then uses this same GI, so the light does not flicker or sparkle from frame to frame, and each frame also renders faster and cleaner. Rendering a frame range with the 3ds Max Render button does the same.

| Option | What it does |
|---|---|
| **Also make a video (AVI, not compressed)** | When all frames are rendered they are also put together into one AVI file with no compression, at the 3ds Max frame rate. The file is large: about 6 MB per frame at 1920 x 1080. |
| **Scenes this is for** | Scenes where only the camera moves. If objects or lights move, turn Calculate GI first off; every frame then calculates its own GI. |


## Caustics

Caustics are the bright patterns that glass, water, mirrors and polished metal throw onto nearby objects. In BlackBoxMtl open <b>Caustics and Rounded Edges</b> and turn on <b>Caustics from reflection and refraction</b>. Nothing else is needed. Light is sent from the lights through these materials once before the render, so caustics are fast and clean, and close to the real thing. Objects with this option cast a real shadow with the bright pattern in it.

| Option | What it does |
|---|---|
| **Caustics (materials that have it on)** | In Render Setup, BLACK BOX RENDER Quality. On by default. Turn it off to render the scene without any caustics. |
| **Photons (million)** | How many light particles are sent. More gives finer and smoother patterns and takes a little longer. 16 is enough for most scenes. |

Caustics are shown in the final render, not in the real-time render.


## Rounded edges

Real objects never have perfectly sharp edges. In BlackBoxMtl open <b>Caustics and Rounded Edges</b> and set <b>Edge Radius</b>. Edges then look rounded by that radius in the render and catch the light. The model is not changed. 0 turns it off.

| Option | What it does |
|---|---|
| **Edges of each object** | Only the edges of each object are rounded. |
| **Also between objects of this material** | Where two objects with this material touch or overlap, the corner between them is smoothed too, as if they were one piece. |


## V-Ray and Corona scenes

1. Save the scene first. Proxy files and converted images go into folders next to it.
2. Right-click an empty spot in the viewport and choose <b>BLACK BOX RENDER</b> &gt; <b>Convert V-Ray / Corona Scene...</b>. To convert only a part, select it and choose <b>Convert Selected Objects...</b>. The same command is in Render Setup under V-Ray and Corona Scenes.
3. Check the counts and press OK. Materials and their maps, lights, the sun and sky, dome HDRIs, cameras and V-Ray and Corona proxies become BLACK BOX RENDER objects, and the renderer changes with them. While it works, a small bar next to the mouse pointer shows what is being converted and how far it is.
4. Read the result window. It lists everything that could not be matched exactly, and whether the scene still needs V-Ray or Corona.

In a Corona scene, the HDRI set under Scene Environment in the Corona render settings becomes a BlackBoxLight dome with that HDRI as its Texture. If the scene already has a dome light, that light is kept and the result window says so. Convert before you save: if you only switch the renderer, the Corona environment is lost once the scene is saved and reopened. Instanced lights stay instances, so changing one changes them all.

A Multi/Sub-Object material keeps every slot, so a frame and its glass that share one material each keep their own material. Ctrl+Z undoes the conversion. Save the result under a new name to keep the original. Plugin maps without a match are turned into images in the <b>BlackBox_Maps</b> folder. Corona objects and materials can be read without Corona, except for a few types named in the result window. V-Ray and Corona decals become <b>BlackBoxDecal</b> with their size, depth, bend, order, mask and list of objects; the fade by angle and the exclusion by layer or object ID are not brought over, and Corona decals are read only in a 3ds Max that has Corona. A decal that is not converted is still rendered. Clipper objects are not converted.

Textures keep their rotation, tiling and offset. When all the maps of a material share one tiling and one angle, the Repeat and Map Angle fields of the BlackBoxMtl show those values, so you can go on editing from there.

A <b>V-Ray Fur</b> object becomes a <b>BlackBoxScatter</b> with Fur and Grass turned on. Length, thickness, taper, segments, the variation values, the amount per area or per face, the density map and the material are brought over. The result is a few strand shapes scattered many times, so it looks close to the original, not identical. Maps for length, thickness, bending and direction and the placement on selected faces are left out and named in the result window. Convert in a 3ds Max that has V-Ray installed.

You can also render the scenes as they are, without converting. Materials, lights, cameras and proxies are read at render time and the scene file is not changed. Use the convert buttons in Render Setup only if you want to edit the result as BlackBoxMtl and BLACK BOX RENDER lights.


### Forest Pack

A <b>Forest Pack</b> object becomes a <b>BlackBoxScatter</b> when you convert the scene or the selected objects. Every tree, plant and stone keeps the place, turn and size that Forest Pack gave it, and the saved scene then opens and renders in a 3ds Max that has no Forest Pack. To keep every place, convert in a 3ds Max that has Forest Pack installed, because the places can only be read there. With <b>Convert Selected Objects...</b>, the materials of the trees and plants that the selected Forest Pack objects use are converted with them.

The objects, their amounts and sizes, the surface, the areas to fill and to keep clear, and the size, turn, slope and collision settings are copied too, so you can scatter again by changing Pattern from Placed to Random. Items that are not scene objects (billboards and library items) are left out and named in the result window. A Forest Color map becomes a random map or a small brightness change for each object, and a Forest Edge map keeps only the map inside it. Converting the whole scene also replaces the old materials and maps that only the Material Editor still holds, so the saved file no longer asks for Forest Pack.

<b>Without Forest Pack</b>: when you open or merge a scene with Forest Pack objects in a 3ds Max that has no Forest Pack, BLACK BOX RENDER asks whether to convert them to BlackBoxScatter. The places cannot be read then, so each object is scattered again from its Forest Pack settings: the objects with their amounts and sizes, the surfaces, the areas to fill and to keep clear, the amount from the distribution map and its size, the grid maps as Grid or Staggered, a path as Along splines, and the size, turn, slope, height, collision and cluster settings. The look is close, but each place is new. Objects that were placed by hand are scattered again too and named in the result window. Items put on reference objects or particles, billboards and library items cannot be brought over. Forest Pack can limit a scatter to the camera view while BlackBoxScatter covers the whole area, so check Limit for large fields of grass. If you answer No, it asks again the next time the scene is opened; when nothing in the scene can be converted, it does not ask. In a script or a render without windows nothing is asked and nothing changes; <b>BlackBoxRender.convertForest false false</b> converts there.


### Chaos Scatter

A <b>Chaos Scatter</b> object in a V-Ray or Corona scene becomes a <b>BlackBoxScatter</b> when you convert the scene or the selected objects. Every instance keeps exactly the place, turn and size that V-Ray or Corona would render, in all three modes (on surfaces, along splines, inside a box), whatever settings and maps placed it. A group stays one object in the list. Hundreds of thousands of instances convert in under a second, and the saved scene opens and renders in a 3ds Max that has no Chaos Scatter.

The objects and their amounts, the surfaces or splines, the include and exclude areas, and the count, size, turn, alignment, slope, height, collision and density map settings are copied too, so you can scatter again by changing Pattern from Placed to Random. A scatter limited to the camera view keeps every place, also outside the view. Edge trimming becomes Cut at the surface edge. A scatter on an animated surface keeps the places of the current frame. Convert in a 3ds Max that has Chaos Scatter installed, because the places can only be read there. <b>BlackBoxRender.convertChaosScatter false</b> converts only the Chaos Scatter objects from a script (true: only the selected ones).

A <b>V-Ray Clipper</b> becomes a <b>BlackBoxClip</b> when you convert the scene or the selected objects. A clipper plane becomes a box large enough to cover the scene, standing on the same plane and cutting the same side. A clipper that cuts with a mesh keeps that mesh as its shape, with the same choice of cutting inside or outside. The include or exclude list, the cut-face material and Use object material are copied. An object with a <b>Corona Slicer</b> material gets a new BlackBoxClip that uses it as the shape; only closed shapes cut. <b>BlackBoxRender.convertClippers false</b> converts only the clippers from a script (true: only the selected ones).

| Option | What it does |
|---|---|
| **Corona proxy (.cgeo)** | Read and converted without Corona installed. |
| **V-Ray proxy (.vrmesh)** | V-Ray must be installed. To use the scene without V-Ray, convert the proxies as described below. |


## BlackBoxProxy: proxies without V-Ray or Corona

![](../installer/guide_img/p_proxy.png)

*The BlackBoxProxy panel.*

1. Open the scene and save it. If it has V-Ray proxies, do this on a computer with V-Ray; Corona proxies do not need Corona.
2. In Render Setup, press <b>Convert Proxies to BlackBoxProxy...</b>. Each proxy is saved as a .bbproxy file in the <b>BlackBox_Proxies</b> folder next to the scene, and a BlackBoxProxy takes its place.
3. Also run <b>Convert All Materials</b> and <b>Convert All Lights</b> if the scene uses V-Ray materials and lights. Save the scene, and copy it together with the BlackBox_Proxies folder.

Position, instances, modifiers, material IDs and UVs are kept. The .vrmesh and .cgeo files are not changed, and Ctrl+Z brings the original proxies back. Animated proxies, hair, particles and proxies with a visibility list are not converted; the result window lists them.

When materials and lights are converted, V-Ray bitmaps become standard 3ds Max Bitmaps with the same tiling, cropping, gamma and brightness. The result window then tells you whether anything in the scene <b>still needs V-Ray</b>.

CoronaShadowCatcherMtl, a VRayMtlWrapper with Matte surface on and the 3ds Max Matte/Shadow material become <b>BlackBoxMatte</b>. CoronaRaySwitchMtl and VRayOverrideMtl become <b>BlackBoxRaySwitch</b>. V-Ray glass stays glass when Fresnel reflections are off, and its fog depth is read in centimeters when Fog Units Scale is on.

BlackBoxProxy stays light in the viewport. Set Display to <b>Preview</b>, <b>Box</b> or <b>Full mesh</b>; the full mesh is always rendered.


## Using objects as lights

1. Select one or more objects and run <b>Objects to Light</b> (Customize User Interface, category BLACK BOX RENDER). You can also create a BlackBoxLight and set Shape to <b>Objects</b>.
2. In the <b>Light Objects</b> rollout, use Pick Object or Choose from List to add objects, and Remove to take one out.
3. Set intensity, color, texture and light group on the light. With Lumens, the value is the total for all objects in the list.

Turn on <b>Keep object material</b> to add the light on top of the object's own material. When the light is off, the objects render with their normal materials.


## Spline lights

![](../installer/guide_img/p_light_spline.png)

*BlackBoxLight with Shape set to Spline.*

1. Create a BlackBoxLight and set Shape to <b>Spline</b>.
2. In the <b>Spline Light</b> rollout, use Pick Spline or Choose from List to add lines, circles or any other spline.
3. Set <b>Thickness</b>, intensity and color. The splines glow as round tubes of that thickness, like neon or LED strips.

<b>Light the ends of open splines</b> closes the two ends of an open spline with glowing caps. Turn it off to leave the ends open. Closed splines such as circles have no ends. With Lumens, the value is for all splines together.


## Post and saving

![](../installer/guide_img/w_post.png)

*The Post tab, laid out in three columns here.*

![](../installer/guide_img/w_save.png)

*The Save tab.*

- After rendering, you can change exposure, tone mapping, color, curves, LUT (.cube, .3dl) and the brightness and color of each light without rendering again.
- Right-click a slider or its number to set it back to the default. Clicking the green dot in front of a changed value does the same.
- <b>Curves</b> start as a straight line with only the two end points. Click the curve to add a point there (up to 4) and drag it. Right-click a point to remove it, or an empty spot to make the curve straight again.
- Five <b>LUTs</b> come with the renderer and are at the top of the LUT list: <b>Cinema Teal Orange</b>, <b>Film Warm</b> and <b>Bleach Bypass</b> for a film look, <b>Commercial Clean</b> for a bright, clean look, and <b>Vlog Soft</b> for a soft, warm look. LUT Amount sets how strongly the look shows. Files you add with Load LUT File... are listed below them.
- Denoise can be Off, Remove Fireflies Only, or AI Denoise with an adjustable amount.
- <b>Lens Effects</b>: Bloom spreads a soft glow around bright areas and Glare (0 to 1) adds streaks of light. Threshold keeps both to the brightest parts. Vignette and Chromatic Aberr. are in the same group.
- Save All writes the final image, channels and masks as separate PNG files, and one PSD with every image as a layer.
- Make mask layers on the <b>Masks</b> tab, or set them up in the scene with the <b>BlackBoxMask</b> helper. Mask layers are enough for most work and can be added after the render. Use BlackBoxMask when you want to merge masks into other scenes or make them by script. <b>Pick in View</b> adds objects by clicking them in the viewport.


## Render channels

![](../installer/guide_img/w_channels.png)

*The Channels tab.*

Choose the channels in Render Setup under <b>Render Channels</b>. They are saved with the final image, and the Channels tab of the render window shows each one. <b>Denoise channels too</b> also removes the noise from them.

| Option | What it does |
|---|---|
| **Diffuse Direct, Diffuse Indirect** | Light on the surfaces, coming from lights and bounced from other surfaces. |
| **Specular, Reflection** | Highlights from lights, and everything else seen in shiny surfaces. |
| **Refraction, Translucency, Subsurface Scattering** | Light through glass, through thin sheets, and below the surface. |
| **Emission, Background** | Glowing surfaces and visible lights, and the sky or backdrop. |
| **Shadow** | White is fully lit, black is fully in shadow. Use it as a Multiply layer. |
| **Diffuse Color** | The surface color without light. |
| **Raw Direct Light, Raw Indirect Light** | Light without the surface color. Multiplied by Diffuse Color it gives the diffuse light again. |
| **Albedo, Normal, Depth, Ambient Occlusion, Object ID, Material ID** | Helper images for selecting and adjusting areas. |

For compositing, turn on <b>EXR</b>. Add the nine light channels from Diffuse Direct to Background in linear color and you get the final image before post. PNG and PSD channels use the exposure and tone of the screen, so their sum is only approximate.


## Render a region or only the selected objects

- Press <b>Region</b> above the image and drag a box: only that part is rendered, and the image you already have stays outside the box.
- Open the arrow next to Region and choose <b>Selected Objects</b> to render only the objects selected in 3ds Max. Everything else keeps the current image, so shadows and reflections of the objects on other surfaces are not updated. After the final render a mask layer of those objects appears on the Masks tab. Without an earlier image, the objects are rendered alone on a transparent background.
- <b>Whole Image</b> in the same menu goes back to normal rendering.


## Mask layers

![](../installer/guide_img/w_masks.png)

*The Masks tab.*

![](../installer/guide_img/p_mask.png)

*The BlackBoxMask panel.*

1. Select objects in 3ds Max and press <b>Add Selected Objects</b> on the Masks tab of the render window. <b>Add Their Material</b> makes a layer from every object that uses the same material. You can also turn on <b>Pick by Click</b> and click objects in the image.
2. Choose what the layer shows in white: <b>Object</b>, <b>Shadow</b> (where it blocks light), <b>Reflection</b> (seen in mirrors and glossy surfaces) and <b>Refraction</b> (seen through glass). Everything else is black.
3. Start a final render. The masks are calculated right after it. If you change a layer later, press <b>Render Masks</b>; the image itself is not rendered again.
4. Press <b>Save All</b> with <b>One PSD file</b> on. The PSD holds the final image with the mask layers in a hidden <b>Masks</b> folder above it.

Layers are saved with the 3ds Max scene. Turn off the dot in front of a layer to leave it out of the file.


## Hiding lights

A light can stay out of the picture and still light the scene. On the light, turn off <b>Visible to camera</b>, <b>Visible in reflections</b> or <b>Visible in refractions</b>, one by one or together.


## BLACK BOX scene file (.bbscene)

A scene set up for BLACK BOX RENDER can be saved as one <b>.bbscene</b> file that carries its own images. Open it on another computer, or after the texture folders have moved, and no image is missing.

1. Right-click an empty spot in the viewport and choose <b>BLACK BOX RENDER</b> &gt; <b>Save BLACK BOX Scene...</b>.
2. To bring it back, choose <b>Open BLACK BOX Scene...</b>. If the current scene is not empty you are asked whether to start a new scene first or to add the file to the current one.
3. The images are taken out into a folder next to the file, named after it with <b>_files</b> at the end, and every map points there. Keep the file and that folder together; if the folder is lost it is made again the next time the file is opened.

| Option | What it does |
|---|---|
| **What is saved** | Objects with their place, layer, visibility and object ID, materials and maps, BLACK BOX lights, sun, cameras, clip, decal, scatter and proxy objects, the environment, the active camera or view, the render settings, and the Post values, the light mix (on or off, brightness and color of each light, and the light layers) and mask layers of the render window. The Post values appear in the render window as soon as the file is opened. Image, HDRI, IES and proxy files go into the file. |
| **Objects with modifiers** | Saved as the shape the modifiers produce and opened as Editable Poly. Instances stay instances. A spline with a render thickness is saved as that mesh. |
| **Displace modifier** | A Displace or VRayDisplacementMod modifier that uses a map with the object's own UVs is not baked into the shape. Its map, strength and center are moved to Displacement in the object's BlackBoxMtl, so the detail is made at render time as before. Other objects that share the material are not changed. |

Not saved: splines without thickness (they become helpers), animation (the current frame is saved), modifier stacks, and the output curve of a map. Groups open as groups. The 3ds Max Noise, Gradient and Gradient Ramp maps are saved as BlackBoxNoise and BlackBoxGradient with the same picture, and Smoke as BlackBoxSmoke. Only what these cannot copy exactly (a gradient with maps in its colors, the Lighting and Normal types, an output curve) and other old-style maps are stored whole as 3ds Max map data. When such a file is opened from the menu you are asked whether to load that data; answer Yes only for a file from a place you trust, because it is read the way a 3ds Max file is. With No, or when the file is opened from a script, those maps come back with default settings. Network paths written in a file are not followed. The result window lists anything that could not be saved exactly. In scripts: <b>BlackBoxRender.saveScene "file" false</b> and <b>BlackBoxRender.openScene "file" false</b>. The .max scene is not touched by saving.


## What is installed

| Option | What it does |
|---|---|
| **BlackBoxMtl** | One material for color, roughness, metal, glass, coat, SSS, emission and layers |
| **BlackBoxLight** | Area, dome, IES and object lights |
| **BlackBoxSun** | Sun and sky, also by date and place |
| **BlackBoxClip** | Cuts objects open with a box or other objects and closes the cut faces |
| **BlackBoxDecal** | Puts labels, stains and signs on surfaces |
| **BlackBoxMask** | Makes a mask image of the chosen objects |
| **BlackBoxProxy** | Large meshes kept in .bbproxy files outside the scene |
| **BlackBoxCamera** | Perspective and orthographic camera with straight verticals and depth of field |
| **BlackBoxScatter** | Spreads objects over surfaces |


## Not supported yet

Motion blur, volumetric fog, displacement in V-Ray and Corona materials (bump is used instead) and some scatter plugins. Items that could not be read are listed in the Log of the render window.


## 3ds Max versions

Setup finds every 3ds Max from 2018 to 2027 on the computer and installs BLACK BOX RENDER for all of them at once. If you add another of these versions later, BLACK BOX RENDER is already available in it.

In 3ds Max 2025 and later the default color management (OCIO) uses different color transforms for the frame window and for saved files. Files saved by a render, and files saved from the BLACK BOX RENDER window, match the BLACK BOX RENDER window. If Save File is on, the 3ds Max frame window itself can look different; use the BLACK BOX RENDER window to judge colors.


## Installing and updating

![](../installer/guide_img/w_settings.png)

*The Settings tab: updates, user guide and about.*

Run <code>BlackBoxRender_Setup.exe</code> with 3ds Max closed. The setup window opens in Korean; the <b>English</b> button in the middle of the window switches it to English. Installing over an older version keeps your settings and presets.

When a newer version has been released, a line appears at the top of the render window. <b>Update Now</b> downloads the new setup file, checks that it is the released file and opens it. Save your work, close 3ds Max and the render window, then press Install. <b>What's New</b> opens the release notes and <b>Later</b> hides the line until the window opens again.

The Settings tab has an <b>Updates</b> group: it shows the installed version, <b>Check for Updates Now</b>, and a checkbox to turn the automatic check off. The check only asks the download page for the latest version number. Nothing about you or your scenes is sent.


## Uninstalling

Remove BLACK BOX RENDER from the Windows list of installed apps, or run <code>Uninstall.exe</code> in the install folder.


## About

- Creator: <b>xxxsky</b>
- YouTube: <a href="https://youtube.com/joycg">youtube.com/joycg</a>
- Community: <a href="https://cafe.naver.com/xxxsky">cafe.naver.com/xxxsky</a>

© 2026 xxxsky. All rights reserved.

3ds Max is a trademark of Autodesk, Inc. BLACK BOX RENDER is an independent product and is not affiliated with, sponsored or endorsed by Autodesk. V-Ray and Corona are trademarks of their owners.

