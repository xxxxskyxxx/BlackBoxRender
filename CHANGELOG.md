# Changes / 바뀐 점

## 0.4.5

- 3ds Max 2018, 2019, 2020, 2021 and 2022 are now supported as well. In these versions the Full preview of BlackBoxScatter draws simpler shapes; the render is the same.
  3ds Max 2018, 2019, 2020, 2021, 2022도 지원합니다. 이 버전에서는 BlackBoxScatter의 전체 미리보기가 단순한 모양으로 그려집니다. 렌더 결과는 같습니다.
- Faster on the graphics card: to reach the same noise, an interior took about 35% less time, a kitchen with many lights about 20% less and an exterior about 30% less in our test scenes (RTX 4090). Preparation is shorter too. Brightness is unchanged.
  그래픽카드 렌더가 빨라졌습니다. 시험 장면에서 같은 노이즈까지 걸리는 시간이 실내는 약 35%, 조명이 많은 주방은 약 20%, 실외는 약 30% 줄었습니다(RTX 4090). 준비 시간도 짧아졌고 밝기는 그대로입니다.
- New map BlackBoxSmoke: the same pattern as the 3ds Max Smoke map, for water waves, smoke and stains. Smoke maps are converted to it. Before, they were turned into an image and waves came out stretched or blurred.
  새 맵 BlackBoxSmoke: 3ds Max의 Smoke 맵과 같은 무늬입니다. 물결, 연기, 얼룩에 씁니다. 변환하면 Smoke 맵이 이 맵으로 바뀝니다. 전에는 그림으로 바뀌어 물결이 늘어지거나 뭉개졌습니다.
- New map BlackBoxMix: stacks up to 8 maps or colors, each with a mask, an amount and one of 16 blend modes. The 3ds Max Mix, Composite and RGB Multiply maps and the V-Ray and Corona mix maps are converted to it.
  새 맵 BlackBoxMix: 맵이나 색을 8층까지 쌓고 층마다 마스크, 양, 섞는 방식(16가지)을 정합니다. 3ds Max의 Mix, Composite, RGB Multiply와 V-Ray, Corona의 혼합 맵이 이 맵으로 변환됩니다.
- Corona proxies (.cgeo) are now converted to BlackBoxProxy, also on a computer without Corona. Proxies saved by older Corona versions, which were missing from the render, are now read too.
  Corona 프록시(.cgeo)도 BlackBoxProxy로 변환됩니다. Corona가 없는 컴퓨터에서도 됩니다. 예전 Corona에서 저장해 렌더에 나오지 않던 프록시도 이제 읽습니다.
- Less noise in scenes with many spots and IES lights: in a wedding hall with about 550 lights, the time to reach the same noise dropped by 23% and 56% in two views (RTX 4090). Brightness is unchanged.
  스포트와 IES 조명이 많은 장면의 노이즈가 줄었습니다. 조명이 약 550개인 예식장의 두 시점에서 같은 노이즈까지 걸리는 시간이 23%, 56% 줄었습니다(RTX 4090). 밝기는 그대로입니다.
- Post: Glare can now be set finely. It starts faint at low values and grows evenly up to 1; before, even 0.01 covered the image with streaks around bright lights. Scenes and presets that use Glare look softer than before, so set the value again if needed.
  보정: 빛줄기(Glare)를 세밀하게 조절할 수 있습니다. 낮은 값에서는 은은하게 시작해 1까지 고르게 커집니다. 전에는 0.01만 줘도 밝은 조명 주위가 빛줄기로 덮였습니다. 빛줄기를 쓰던 장면과 프리셋은 전보다 약하게 보이니 필요하면 값을 다시 정하세요.
- IES lights: the shape shown in views is now drawn small at the light instead of stretching toward the target. Set its size with IES View Size under Shape and Visibility (30 cm by default).
  IES 조명: 뷰에 보이는 배광 모양이 타깃 쪽으로 길게 늘어나지 않고 조명 자리에 작게 그려집니다. 크기는 모양과 보이기의 뷰의 IES 크기에서 정합니다(기본 30cm).
- Fixed: bump from Noise, Smoke and Gradient maps came out about 100 times too weak after converting V-Ray, Standard and Physical materials, so water looked flat. It now matches V-Ray; image bump is 15% stronger, also to match. Convert the original scene again to get this. Scenes already converted keep their values.
  고침: V-Ray, Standard, Physical 재질을 변환하면 Noise, Smoke, Gradient 맵의 범프가 약 100배 약하게 들어가 물이 평평해 보였습니다. 이제 V-Ray와 같습니다. 그림 범프도 V-Ray에 맞춰 15% 세졌습니다. 적용하려면 원본 장면을 다시 변환하세요. 이미 변환한 장면의 값은 그대로입니다.
- Fixed: dark streaks on reflective or glass surfaces with strong bump or normal maps.
  고침: 범프나 노멀 맵을 세게 쓴 반사·유리 표면에 생기던 어두운 줄.
- Fixed: 3ds Max standard lights with Decay turned on came out far too bright.
  고침: 감쇠(Decay)를 켠 3ds Max 기본 조명이 훨씬 밝게 나오던 문제.
- Fixed: a Corona proxy with vertex colors used them in place of its UVs, so its textures were wrong.
  고침: 정점 색이 들어 있는 Corona 프록시가 UV 대신 정점 색을 써서 텍스처가 잘못 나오던 문제.

## 0.4.4

- Lights: turning a light or a light layer on or off, or changing its brightness or color, now shows at once in Real-time without starting the render again, and also after Real-time is stopped. If graphics card memory is low, Real-time renders again as before.
  조명: 조명이나 조명 레이어를 켜고 끄거나 밝기와 색을 바꾸면 실시간에서 다시 렌더하지 않고 바로 보입니다. 실시간을 멈춘 뒤에도 됩니다. 그래픽카드 메모리가 모자라면 전처럼 다시 렌더합니다.
- Fixed: after Real-time was stopped, switching lights did nothing, and in a scene with a single light and no environment the image could stay black.
  고침: 실시간을 멈춘 뒤 조명을 켜고 꺼도 바뀌지 않았고, 환경 없이 조명이 하나인 장면에서는 이미지가 검게 남을 수 있었습니다.
- New: if the lights that are still on are very dim, for example after the sky is turned off, the Lights tab shows Match Exposure and Restore Exposure. Exposure (EV) in Post now goes up to 14.
  새 기능: 하늘을 끈 뒤처럼 켜 둔 조명이 아주 어두우면 조명 탭에 노출 맞추기와 노출 되돌리기가 나옵니다. 보정의 노출 (EV)은 14까지 올릴 수 있습니다.
- Light list: the light selected in 3ds Max is shown in orange (also when one of its instances is selected), an arrow selects the light and its instances in 3ds Max, HDR marks lights and environments that use an HDRI, and the color box shows the light's color in the scene and follows its changes.
  조명 목록: 3ds Max에서 선택된 조명이 주황색으로 보이고(인스턴스 하나만 선택해도 같음), 화살표로 그 조명과 인스턴스를 3ds Max에서 선택할 수 있습니다. HDRI를 쓰는 조명과 환경에는 HDR이 표시되고, 색 칸은 장면의 조명 색을 보여 주며 색을 바꾸면 따라 바뀝니다.
- .bbscene: light layers, and the on/off, brightness and color set for each light in the Lights tab, now come back on the right lights after the file is opened. The same goes for mask layers.
  .bbscene: 조명 레이어와 조명 탭에서 조명마다 정한 켜고 끄기·밝기·색이 파일을 열었을 때 제 조명에 그대로 돌아옵니다. 마스크 레이어도 같습니다.
- Safer: a LUT path that points to another computer or a web address, written in a scene, preset or settings file, is no longer opened. If a LUT of the same name is on this computer, it is used instead. A LUT picked with Load LUT File... from a shared folder is copied to this computer and keeps working.
  더 안전하게: 장면, 프리셋, 설정 파일에 적힌 LUT 경로가 다른 컴퓨터나 웹 주소이면 더 이상 열지 않습니다. 같은 이름의 LUT가 이 컴퓨터에 있으면 그것을 씁니다. LUT 파일 불러오기로 공유 폴더에서 직접 고른 LUT는 이 컴퓨터로 복사되어 그대로 쓸 수 있습니다.

## 0.4.3

- Region: only the pixels inside the box are rendered, the box and the rendered part now match exactly, and the image you already have stays outside it, also when the real-time size and the final size differ.
  Region(영역): 테두리 안의 화소만 렌더하고, 테두리와 렌더된 부분이 정확히 맞습니다. 바깥에는 지금까지의 이미지가 그대로 남으며, 실시간 크기와 최종 크기가 달라도 같습니다.
- New: the arrow next to Region has Selected Objects. Only the objects selected in 3ds Max are rendered, in real time and in the final render, and a mask layer of those objects is added after the final render.
  새 기능: Region 옆 화살표에 선택된 물체가 생겼습니다. 실시간과 최종 렌더 모두 3ds Max에서 선택된 물체만 렌더하고, 최종 렌더가 끝나면 그 물체의 마스크 레이어가 저절로 만들어집니다.
- AI Render: right-click a result to delete the selected results or all of them (they go to the Recycle Bin). Images deleted in the folder disappear from the list too.
  AI 렌더: 결과를 오른쪽 클릭해 선택된 결과나 모든 결과를 지울 수 있습니다(휴지통으로 갑니다). 폴더에서 지운 이미지도 목록에서 사라집니다.
- The Post values of the render window are always saved in .bbscene and .max files, also when the render window is closed or busy, and appear in the render window as soon as the file is opened. Before, they were applied only at the next render.
  렌더 창의 보정값(Post)이 .bbscene과 .max 파일에 항상 저장됩니다(렌더 창이 닫혀 있거나 바쁠 때도). 파일을 열면 렌더 창에 바로 나타납니다. 전에는 다음 렌더를 할 때에야 적용됐습니다.
- Fixed: the image stayed black when all Post values were saved as 0.
  고침: 보정값이 모두 0으로 저장된 경우 이미지가 검게 나오던 문제.

## 0.4.2

- New: BLACK BOX scene file (.bbscene). Save BLACK BOX Scene... in the BLACK BOX RENDER right-click menu writes the objects, materials and maps, lights, cameras, environment, render settings and render window adjustments into one file, together with every image, HDRI, IES and proxy file they use. Open BLACK BOX Scene... brings it back; the images are taken out into a folder next to the file and all maps point there, so nothing is missing on another computer or after the texture folders move.
  새 기능: BLACK BOX 장면 파일(.bbscene). 오른쪽 클릭 메뉴 BLACK BOX RENDER의 BLACK BOX 장면 저장...이 물체, 재질과 맵, 조명, 카메라, 환경, 렌더 설정, 렌더 창 보정을 거기에 쓰인 그림·HDRI·IES·프록시 파일과 함께 파일 하나에 씁니다. BLACK BOX 장면 열기...로 다시 불러오면 그림이 파일 옆 폴더로 꺼내지고 모든 맵이 그곳을 가리켜서, 다른 컴퓨터에서 열거나 텍스처 폴더가 옮겨져도 빠지는 그림이 없습니다.
- In a .bbscene file an object with modifiers is saved as the shape they produce and opens as Editable Poly; instances stay instances. A Displace (or VRayDisplacementMod) modifier that uses a map with the object's UVs is not baked in: its map, strength and center move to Displacement in that object's BlackBoxMtl. Other objects sharing the material keep it as it was.
  .bbscene 파일에서 수정자가 있는 물체는 결과 모양으로 저장되고 Editable Poly로 열리며, 인스턴스는 인스턴스로 남습니다. 물체의 UV로 맵을 쓰는 Displace(또는 VRayDisplacementMod) 수정자는 모양에 굽지 않고, 맵·세기·중심값을 그 물체 BlackBoxMtl의 Displacement로 옮깁니다. 같은 재질을 쓰는 다른 물체의 재질은 그대로입니다.
- Opening a .bbscene from another person is kept safe: 3ds Max map data stored in the file (old-style maps that have no BLACK BOX version) is loaded only after you answer Yes to a question, and never when the file is opened from a script; network paths and web addresses written in the file are skipped, only image, IES, proxy and similar files are put in or taken out, and damaged data is left out. All of these are listed in the result window.
  남에게 받은 .bbscene을 열 때의 안전: 파일에 든 3ds Max 맵 데이터(BLACK BOX 맵으로 바꿀 수 없는 예전 방식 맵)는 물음에 예라고 답한 뒤에만 읽고, 스크립트로 열 때는 읽지 않습니다. 파일에 적힌 네트워크 경로와 웹 주소는 건너뛰고, 그림·IES·프록시 같은 종류의 파일만 넣고 꺼내며, 망가진 데이터는 빼고 엽니다. 모두 결과 창에 나옵니다.
- New maps BlackBoxNoise and BlackBoxGradient. They give the same picture as the 3ds Max Noise, Gradient and Gradient Ramp maps. Saving a .bbscene and Convert Scene turn those maps into the new ones, so a saved file opens without a question about 3ds Max map data. Maps that cannot be copied exactly (a gradient with maps in its colors, the Lighting and Normal types, an output curve) stay as they are.
  새 맵 BlackBoxNoise, BlackBoxGradient. 3ds Max의 Noise, Gradient, Gradient Ramp와 같은 그림이 나옵니다. .bbscene으로 저장하거나 장면을 변환하면 그 맵들이 새 맵으로 바뀌므로, 저장한 파일을 열 때 3ds Max 맵 데이터를 묻지 않습니다. 똑같이 옮길 수 없는 맵(색 자리에 맵을 넣은 그라디언트, Lighting·Normal 종류, 출력 곡선을 쓴 것)은 그대로 둡니다.
- Displacement in BlackBoxMtl has new detail controls. Detail Size (mm) sets the smallest shape that is built, and lines and edges get it first. Line Width (mm) widens or narrows dark lines such as tile joints, Line Sharpness makes their walls steeper, Fine Pattern x and Pattern Size (mm) make the small pattern stronger or weaker without touching the lines, and Low / High use only part of the map's gray range. With the default values the result is the same as before.
  BlackBoxMtl의 Displacement에 디테일 조절이 생겼습니다. 디테일 크기(mm)는 만들어지는 가장 작은 모양의 크기이고, 선과 모서리에 먼저 쓰입니다. 선 너비(mm)는 타일 줄눈처럼 어두운 선을 넓히거나 좁히고, 선 선명도는 그 벽을 가파르게 세웁니다. 잔무늬 배수와 잔무늬 크기(mm)는 선은 그대로 두고 잔무늬만 세게 또는 약하게 하며, 낮음 / 높음은 맵의 밝기 구간 일부만 씁니다. 기본값에서는 전과 같은 결과가 나옵니다.
- The 3ds Max Noise map is now rendered with its own pattern: type, levels, phase, thresholds, coordinates and maps in both colors. Before, it was replaced by a similar-looking noise.
  3ds Max의 Noise 맵이 이제 원래 무늬 그대로 렌더됩니다(종류, 레벨, 위상, 범위, 좌표, 두 색에 넣은 맵). 전에는 비슷한 노이즈로 바꿔 그렸습니다.
- Fixed: bump from a Noise map or a triplanar map leaned the wrong way on rotated objects.
  고침: 돌려 놓은 물체에서 Noise 맵이나 Triplanar 맵으로 만든 범프의 방향이 틀어지던 문제.
- Scripts: BlackBoxRender.saveScene "file" false and BlackBoxRender.openScene "file" false.
  스크립트: BlackBoxRender.saveScene "파일" false, BlackBoxRender.openScene "파일" false.

## 0.4.1

- A cut-out image (PNG, TGA with transparency) in an Opacity slot now cuts out by itself. BlackBoxBitmap with Use Channel left at RGB reads the image's alpha when it sits in Opacity and the image really has transparent areas; before, it read the color, so the whole card stayed solid until you switched Use Channel to Alpha by hand. Black-and-white mask images work as before, and Luminance still forces the color to be used. Converting a scene also carries over a VRayBitmap whose Mono output or RGB output is set to Alpha.
  오려 낸 그림(투명한 곳이 있는 PNG, TGA)을 Opacity 칸에 넣으면 저절로 오려집니다. Use Channel을 RGB로 둔 BlackBoxBitmap이 Opacity에 꽂혀 있고 그림에 실제로 투명한 곳이 있으면 알파를 읽습니다. 전에는 색을 읽어서, Use Channel을 직접 Alpha로 바꾸기 전에는 판 전체가 막혀 보였습니다. 흑백 마스크 그림은 전과 같고, Luminance를 고르면 색을 쓰게 할 수 있습니다. 장면을 변환할 때 Mono output이나 RGB output을 Alpha로 둔 VRayBitmap도 그대로 옮깁니다.
- Convert Scene and Convert Selected Objects show a small progress bar next to the mouse pointer: what is being converted now (lights, materials, proxies...), how many are done, and the overall percentage.
  장면 변환과 선택된 물체 변환을 하는 동안 마우스 옆에 작은 진행 막대가 나옵니다. 지금 바꾸는 것(조명, 재질, 프록시...)과 끝난 개수, 전체 진행률을 보여 줍니다.

## 0.4.0

- GI Cache (Render Setup, on by default): the light that bounces between surfaces is calculated once before the render and reused, so interiors reach the same noise level about three times sooner at the same brightness. Not used in real-time or when several frames are rendered without Animation GI.
  GI 캐시(렌더 설정, 기본 켜짐): 면 사이에서 튀는 빛을 렌더 전에 한 번 계산해 두고 다시 써서, 실내 장면이 같은 노이즈에 닿는 시간이 약 3분의 1로 줄고 밝기는 그대로입니다. 실시간과, 애니메이션 GI 없이 여러 프레임을 렌더할 때는 쓰지 않습니다.
- Fixed: light from a large HDRI (2K and wider, strongest at 4K and when the scene also has lights or glowing objects) was picked with too few random digits, so one direction in five was never chosen and the others did not follow the brightness of the picture. Rooms lit by an HDRI through windows came out too dark and noisier than they should. In the test interior the whole picture is now 16% brighter and the floor by the window 1.3 to 1.4 times brighter, which is the amount it was darker than V-Ray. The same problem with glowing objects made of very many triangles is fixed too.
  고침: 큰 HDRI(가로 2K 이상, 4K에서 가장 크고 장면에 조명이나 발광 물체가 함께 있을 때 더 큼)에서 빛 방향을 뽑을 때 난수의 자릿수가 모자라, 다섯 방향에 하나는 아예 뽑히지 않고 나머지도 그림의 밝기대로 뽑히지 않던 문제. HDRI 빛이 창으로 드는 방이 실제보다 어둡고 노이즈도 많았습니다. 시험한 실내 장면은 전체가 16% 밝아지고 창가 바닥은 1.3~1.4배 밝아졌는데, V-Ray보다 어둡던 크기와 같습니다. 삼각형이 아주 많은 발광 물체에서 생기던 같은 문제도 고쳤습니다.
- With GI Cache on, the render now decides by itself how to divide its light samples between lights and glowing objects on one side and sky and sun on the other. It tries three splits while the GI Cache is being prepared and keeps the one that reaches the same noise soonest, so a room lit mostly through its windows no longer spends 60% of the samples on lamps that add almost nothing. This costs no extra time.
  GI 캐시를 켜면 조명 표본을 조명·발광 물체 쪽과 하늘·해 쪽에 어떻게 나눌지 렌더가 스스로 정합니다. GI 캐시를 준비하는 동안 세 가지 몫을 그려 보고 같은 노이즈에 가장 빨리 닿는 것을 씁니다. 창으로 드는 빛이 대부분인 방에서 표본의 60%를 거의 보탬이 없는 조명에 쓰던 일이 없어집니다. 시간은 더 들지 않습니다.
- BlackBoxMtl: new Color Bleed value in Global Illumination (GI). It sets how much of the material's color goes into the light it bounces onto other objects: 1 follows GI Desaturate in Render Setup, 0 bounces gray light only. Use it to stop one strong material (a red sofa, a green wall) from tinting the room while everything else keeps its exact color.
  BlackBoxMtl: Global Illumination (GI)에 색 번짐(Color Bleed) 값이 생겼습니다. 이 재질의 색이 다른 물체에 튀는 빛에 얼마나 묻어가는지 정합니다. 1은 렌더 설정의 GI 색 번짐 줄이기를 그대로 따르고, 0은 회색 빛만 튑니다. 다른 재질의 색은 정확하게 두고 색이 강한 재질 하나(빨간 소파, 초록 벽)만 방을 물들이지 않게 할 때 씁니다.
- Convert Scene sets GI Desaturate to match the old renderer: 0 for Corona and V-Ray GPU, and the GI saturation value for V-Ray. With the BLACK BOX default of 70 the color that wood and floors throw onto the walls was weaker than in V-Ray. A scene that already uses BLACK BOX RENDER keeps its value.
  장면 변환이 GI 색 번짐 줄이기를 원래 렌더러에 맞춥니다. Corona와 V-Ray GPU는 0, V-Ray는 GI saturation 값을 따릅니다. BLACK BOX 기본값 70으로는 나무와 바닥이 벽에 번지는 색이 V-Ray보다 옅었습니다. 이미 BLACK BOX RENDER를 쓰는 장면의 값은 그대로 둡니다.
- BlackBoxScatter: picking a name in the Objects to Scatter list now marks that object in the viewports with a yellow box and flashes it, so you can see which object it is. The box shows through other objects, and the scatter stays selected.
  BlackBoxScatter: 뿌릴 물체 목록에서 이름을 선택하면 그 물체가 뷰포트에 노란 상자로 표시되고 한 번 깜박여, 어느 물체인지 바로 알 수 있습니다. 상자는 다른 물체에 가려도 보이고, 스캐터는 선택된 채로 남습니다.
- Fixed: a V-Ray Clipper made by picking a mesh in the viewport keeps that mesh inside itself. It was converted to a box that covers the scene, so the objects in its list disappeared from the render. The mesh is now taken out as a new object (name_Shape) and used as the shape. A mesh clipper with no mesh is turned off, as in V-Ray.
  고침: 화면에서 메시를 골라 만든 V-Ray Clipper는 그 메시를 안에 품고 있습니다. 이것을 장면을 덮는 상자로 바꿔서, 목록의 물체가 렌더에서 사라지던 문제. 이제 품은 메시를 새 물체(이름_Shape)로 꺼내 모양으로 씁니다. 메시가 없는 메시 클리퍼는 V-Ray처럼 꺼 둡니다.
- Fixed: light that passes straight through glass (shadows and bounced light) lost its reflection twice, once going in and once coming out, and ignored the reflection strength of the material. Rooms behind double glazing came out about 30% darker than in V-Ray. Measured against V-Ray 7 with glass sheets of refractive index 1.2 to 3.0, the light that gets through now matches within 1%.
  고침: 유리를 곧게 지나는 빛(그림자와 반사광)이 들어갈 때와 나올 때 반사 손실을 두 번 빼고 재질의 반사 세기도 무시하던 문제. 겹유리 창 안쪽 방이 V-Ray보다 30%쯤 어둡게 나왔습니다. 굴절률 1.2~3.0인 유리판으로 V-Ray 7과 견주면 이제 통과하는 빛이 1% 안으로 같습니다.
- Fixed: an object with no material used its object color with gamma applied one time too many, so a mid grey reflected 17% of the light instead of 45%. Rooms with large walls that have no material came out dark. The color is now used the same way as a material color, as V-Ray does.
  고침: 재질이 없는 물체가 물체 색에 감마를 한 번 더 걸어, 중간 회색이 빛을 45%가 아니라 17%만 반사하던 문제. 재질 없는 큰 벽이 있는 방이 어둡게 나왔습니다. 이제 V-Ray처럼 물체 색을 재질 색과 같은 값으로 씁니다.
- Fixed: a V-Ray dome light with Lock texture to icon showed its HDRI turned the wrong way when the light was rotated, so the sun and the bright side of the sky came from another direction. The render and the converted BlackBoxSky now follow the direction V-Ray shows.
  고침: Lock texture to icon을 켠 V-Ray 돔 조명을 돌려 두면 HDRI가 반대로 돌아가, 해와 하늘의 밝은 쪽이 다른 방향에서 오던 문제. 이제 렌더와 변환된 BlackBoxSky가 V-Ray와 같은 방향을 봅니다.
- Fixed: a VRayBitmap placed through a VRayUVWRandomizer ignored the rotation, tiling and offset written in the randomizer, so wood grain could run sideways (a 90 degree turn) after conversion.
  고침: VRayUVWRandomizer를 거쳐 놓인 VRayBitmap이 무작위 맵에 적힌 회전·반복·이동을 무시해, 변환한 뒤 나뭇결이 옆으로 눕던(90도 회전) 문제.
- Fixed: VRayMultiSubTex random hue, saturation and gamma were read in the wrong units. Floor boards came out in rainbow colors, and after that fix all boards had the same brightness. The amounts now follow what V-Ray 7 renders.
  고침: VRayMultiSubTex의 무작위 색조·채도·감마를 다른 단위로 읽던 문제. 바닥 널이 무지개색으로 나왔고, 그것을 고친 뒤에는 널마다 밝기가 똑같았습니다. 이제 V-Ray 7이 렌더하는 폭을 따릅니다.
- Fixed: a render could stop after a few dozen samples reporting noise nan%, when a part of the picture was still completely black.
  고침: 화면 일부가 아직 완전히 검을 때, 표본 수십 개에서 noise nan%로 렌더가 끝나 버리던 문제.
- The version is now 0.4.
  버전이 0.4가 되었습니다.

## 0.3.0

- Animation: new Animation rollout in Render Setup. It shows the frame range set in 3ds Max, takes your own frames, a folder, a file name and a format, and renders the frames with Render Animation. With Calculate GI first, the bounced light is calculated along the camera path at every 2nd or 3rd frame before rendering (no pictures are made), and every frame uses that same GI: the light does not flicker or sparkle between frames, and frames render faster and cleaner (in tests, flicker 4 to 14 times lower and about 30% less time per frame). Rendering a frame range with the 3ds Max Render button uses it too. For scenes where only the camera moves.
  애니메이션: 렌더 설정에 Animation(애니메이션) 롤아웃이 생겼습니다. 3ds Max에 설정된 프레임 범위를 보여 주고, 원하는 프레임·폴더·파일 이름·확장자를 받아 Render Animation으로 프레임을 렌더합니다. GI 먼저 계산을 켜면 렌더 전에 카메라 길을 2~3프레임씩 건너가며 간접광만 계산하고(그림은 만들지 않음) 모든 프레임이 그 GI를 함께 씁니다. 프레임 사이에 빛이 흔들리거나 반짝이지 않고, 프레임도 더 빠르고 깨끗하게 렌더됩니다(시험에서 흔들림 4~14배 감소, 프레임당 시간 약 30% 감소). 3ds Max의 렌더 단추로 프레임 범위를 렌더할 때도 씁니다. 카메라만 움직이는 장면용입니다.
- Animation: Also make a video puts all rendered frames into one AVI file with no compression. `BlackBoxRender.renderAnimation()` starts the same render from MAXScript.
  애니메이션: 영상 파일도 만들기를 켜면 렌더한 모든 프레임을 압축하지 않은 AVI 파일 하나로 묶습니다. MAXScript에서는 `BlackBoxRender.renderAnimation()`으로 같은 렌더를 시작합니다.
- Caustics: turn on Caustics from reflection and refraction in a BlackBoxMtl and its reflected and refracted light makes bright patterns on nearby objects. Light is sent from the lights through these materials once before the render, so it is fast (well under a second for 16 million photons on a GPU) and matches the exact calculation in brightness. Works for glass, water, mirrors and polished metal. Render Setup has an on/off switch and the photon count. The old Allow caustics option is gone. Not shown in the real-time render.
  코스틱: BlackBoxMtl에서 반사·굴절 코스틱 만들기만 켜면 그 재질이 반사하거나 굴절시킨 빛이 주변 물체에 밝은 무늬를 만듭니다. 렌더 전에 조명에서 빛을 한 번 쏘아 모으는 방식이라 빠르고(GPU에서 광자 1,600만 개에 1초 미만) 밝기가 정확한 계산과 맞습니다. 유리, 물, 거울, 광택 금속에 씁니다. 렌더 설정에는 전체 켬/끔과 광자 수가 있습니다. 예전의 코스틱 허용 옵션은 없어졌습니다. 실시간 렌더에는 나오지 않습니다.
- BlackBoxMtl: Edge Radius makes sharp edges look rounded by that radius at render time, without changing the model. Round only the edges of each object, or also the corners where objects of the same material touch or overlap.
  BlackBoxMtl: 모서리 반지름을 주면 모델을 바꾸지 않고 날카로운 모서리가 그 반지름만큼 둥글게 렌더됩니다. 물체마다 자기 모서리만 둥글게 하거나, 같은 재질의 물체끼리 닿거나 겹친 자리까지 부드럽게 이을 수 있습니다.
- BlackBoxScatter copies lights too. A light in the Objects to scatter list, or a light inside a group in that list (a street lamp with its pole, for example), is copied to every place together with the objects, with the same position, rotation and scale. Area, disk, sphere, cylinder, spot and IES lights are copied; sun, dome, spline, mesh and object lights are not. All copies share one line in the light mix. The viewport shows the objects only, and Bake does not make light copies.
  BlackBoxScatter가 조명도 복사합니다. 뿌릴 물체 목록에 넣은 조명이나 그 목록의 그룹 안에 든 조명(예: 기둥과 함께 묶은 가로등)이 물체와 같은 자리·회전·크기로 자리마다 복사됩니다. 사각, 원판, 구, 원통, 스폿, IES 조명을 복사하고 해, 돔, 스플라인, 메시, 물체 조명은 복사하지 않습니다. 복사된 조명은 조명 믹스에서 한 줄로 함께 조절됩니다. 뷰포트에는 물체만 보이고, Bake는 조명 사본을 만들지 않습니다.
- Chaos Scatter objects in V-Ray and Corona scenes convert to BlackBoxScatter with every instance kept exactly where V-Ray or Corona renders it (on surfaces, along splines, inside a box). Groups stay one object, the settings are copied for scattering again, and the scene then opens without Chaos Scatter. `BlackBoxRender.convertChaosScatter` does the same from a script.
  V-Ray·Corona 장면의 Chaos Scatter 물체를 V-Ray나 Corona가 렌더하는 자리 그대로(표면 위, 스플라인 따라, 상자 안) BlackBoxScatter로 바꿉니다. 그룹은 물체 하나로 남고, 다시 뿌릴 때 쓸 설정도 옮겨지며, 바꾼 장면은 Chaos Scatter 없이 열립니다. 스크립트에서는 `BlackBoxRender.convertChaosScatter`로 같은 일을 합니다.
- V-Ray Clipper objects convert to BlackBoxClip with the scene or the selected objects: a plane becomes a box that covers the scene and cuts the same side, a mesh clipper keeps its mesh and its inside / outside choice, and the include / exclude list and the cut-face material are copied. An object with a Corona Slicer material gets a BlackBoxClip that uses it as the shape. New script function BlackBoxRender.convertClippers.
  V-Ray Clipper가 장면 변환과 선택된 물체 변환에서 BlackBoxClip으로 바뀝니다. 평면은 장면을 덮는 상자가 되어 같은 쪽을 자르고, 메시 클리퍼는 메시와 안쪽·바깥쪽 선택을 그대로 옮기며, 넣을 물체·뺄 물체 목록과 단면 재질도 옮겨집니다. Corona Slicer 재질이 붙은 물체에는 그 물체를 모양으로 쓰는 BlackBoxClip이 생깁니다. 스크립트 함수 BlackBoxRender.convertClippers가 새로 생겼습니다.
- Fixed: a V-Ray Physical Camera with tilt correction (Auto vertical tilt, vertical or horizontal tilt) was rendered and converted with a narrower field of view, more so the stronger the tilt. It now shows exactly the same view as before.
  고침: 기울기 보정(자동 수직 보정, 수직·수평 기울기)이 있는 V-Ray 물리 카메라가 화각이 좁게 렌더되고 변환되던 문제(기울기가 클수록 더 좁아짐). 이제 원래 화면과 똑같이 보입니다.
- Fixed: a map whose plugin is not installed (for example Forest Color in a 3ds Max without Forest Pack) was removed during conversion together with the map inside it, so leaves and other scattered sources came out grey. The map inside is now kept.
  고침: 플러그인이 설치되지 않은 맵(예: Forest Pack이 없는 3ds Max의 Forest Color)이 변환 때 안에 든 맵까지 통째로 빠져, 나뭇잎 같은 스캐터 소스가 회색으로 나오던 문제. 이제 안에 든 맵을 그대로 씁니다.
- Converting only the selected objects now also converts the materials of the objects a selected Chaos Scatter spreads.
  선택된 물체만 바꿀 때, 선택된 Chaos Scatter가 뿌리는 물체의 재질도 함께 바꿉니다.
- The version is now 0.3.
  버전이 0.3이 되었습니다.

## 0.2.0

- After a conversion the Material Editor shows the converted materials. Its previews were still drawn by V-Ray or Corona when the scene kept a separate renderer for the Material Editor, so BlackBoxMtl came out black, gray or empty. Converting the whole scene now ties the Material Editor to BLACK BOX RENDER, and converting only the selected objects or only the materials sets BLACK BOX RENDER as the Material Editor renderer. The Use BLACK BOX RENDER command does the same.
  변환한 뒤 재질 편집기에 바뀐 재질이 제대로 보입니다. 장면이 재질 편집기용 렌더러를 따로 두고 있으면 미리보기를 여전히 V-Ray나 Corona가 그려서 BlackBoxMtl이 검거나 회색으로, 또는 빈 칸으로 나왔습니다. 이제 장면 전체를 바꾸면 재질 편집기가 BLACK BOX RENDER를 따르고, 선택된 물체나 재질만 바꾸면 재질 편집기용 렌더러만 BLACK BOX RENDER가 됩니다. Use BLACK BOX RENDER 명령도 같습니다.
- BlackBoxScatter: new Fur and Grass rollout. With no objects to scatter, it makes a few strand shapes itself (length, thickness, taper, bending by gravity, lean, curl, flat blade or round strand, differences from strand to strand) and scatters them with all the usual scatter settings. Strands hang toward the ground on walls and on the underside of objects too. They take their own material or the color of the scatter.
  BlackBoxScatter에 털과 풀(Fur and Grass) 롤아웃이 생겼습니다. 뿌릴 물체가 없으면 가닥 모양 몇 개를 직접 만들어(길이, 굵기, 끝 가늘기, 중력에 의한 휘어짐, 기울기, 곱슬, 납작한 잎이나 둥근 가닥, 가닥마다의 차이) 스캐터의 설정대로 뿌립니다. 벽이나 물체 아래쪽에서 자란 가닥도 땅 쪽으로 처집니다. 가닥은 따로 고른 재질이나 스캐터 물체의 색으로 나옵니다.
- Converting a scene turns V-Ray Fur into a BlackBoxScatter with Fur and Grass: length, thickness, taper, segments, variation, amount per area or per face, density map and material are brought over. The look is close, not identical.
  장면을 바꿀 때 V-Ray Fur가 털과 풀을 켠 BlackBoxScatter로 바뀝니다. 길이, 굵기, 끝 가늘기, 마디 수, 차이 값, 넓이당·면당 개수, 밀도 맵, 재질을 옮깁니다. 똑같지는 않고 비슷한 모습이 됩니다.
- The material buttons of BlackBoxDecal, BlackBoxClip and the strands of BlackBoxScatter can be dragged into the Material Editor, and a new Show in Material Editor button puts the same material (not a copy) there.
  BlackBoxDecal, BlackBoxClip, BlackBoxScatter 가닥의 재질 단추를 재질 편집기로 끌어 놓을 수 있습니다. 새 Show in Material Editor(재질 편집기에서 보기) 단추는 복사본이 아닌 같은 재질을 재질 편집기에 올립니다.
- Converting V-Ray and Corona materials: a map inside VRayColor2Bump keeps its rotation and tiling (it was baked to an image), a rotated Corona bitmap with real-world size keeps its rotation, and the Repeat and Map Angle fields of the converted BlackBoxMtl show the tiling and angle that its maps share. A BlackBoxMtl loaded from a file no longer overwrites the rotation of its maps when the same Repeat or Map Angle value is typed again.
  V-Ray·Corona 재질 변환: VRayColor2Bump 안의 맵이 회전과 반복을 유지합니다(전에는 그림으로 구워졌습니다). 실제 크기를 쓰는 Corona 비트맵의 회전도 유지하고, 바뀐 BlackBoxMtl의 Repeat와 Map Angle 칸에는 맵들이 함께 쓰는 반복 수와 각도가 나옵니다. 파일에서 불러온 BlackBoxMtl에 같은 Repeat·Map Angle 값을 다시 넣어도 맵의 회전을 덮어쓰지 않습니다.
- The version is now 0.2.
  버전이 0.2가 되었습니다.
- File windows for images, HDRI, IES and PBR maps have a Bookmarks menu next to Open: add the folder you are in, jump to a bookmarked folder, remove it. Bookmarks are kept for every 3ds Max version.
  이미지, HDRI, IES, PBR 맵을 고르는 파일 창의 열기 단추 옆에 북마크 메뉴가 생겼습니다. 지금 폴더를 추가하고, 북마크한 폴더로 바로 가고, 지울 수 있습니다. 북마크는 모든 3ds Max 버전이 함께 씁니다.
- BlackBoxBitmap: the Image button shows the name of the chosen file (it stayed None), with the full path as a tooltip, and the file window opens in the folder of the current image. Color Correction and Levels moved above Tiling and Rotation. The File button of BlackBoxProxy shows the file name too.
  BlackBoxBitmap: Image 단추에 고른 파일 이름이 보입니다(전에는 None으로 남았습니다). 풍선말로 전체 경로가 나오고, 파일 창은 지금 이미지가 있는 폴더에서 열립니다. 색 보정과 레벨을 반복·회전 위로 올렸습니다. BlackBoxProxy의 File 단추에도 파일 이름이 보입니다.
- Stop (was Cancel) ends a final render early and makes the final image from what has been rendered so far: denoise, channels, light mix and masks. Turning the real-time render off does the same with the real-time image. Nothing is saved automatically.
  멈추기(전의 취소)를 누르면 그때까지 계산한 것으로 최종 이미지를 만듭니다(노이즈 제거, 채널, 조명 믹스, 마스크). 실시간 렌더를 끌 때도 같습니다. 자동 저장은 하지 않습니다.
- Dark interiors: rooms that light reaches only through a door or after several bounces were 45 to 96% too dark, and the darkest stopped at 12 samples. Three causes fixed. Auto exposure measured too few pixels where light is rare. Firefly Clamp cut ordinary bounced light together with fireflies; it now acts on light that passes glass, mirrors and sharp gloss, and leaves diffuse bounced light up to 100 times the value. The noise measure took pixels that no light had reached yet for finished ones. Measured against 12,000 sample references: 0.55 to 1.00, 0.37 to 1.00 and 0.04 to 1.00 of the right brightness.
  어두운 실내: 문이나 여러 번의 반사를 거쳐야 빛이 닿는 방이 정답보다 45~96% 어두웠고, 가장 어두운 방은 12표본에서 렌더가 끝났습니다. 원인 셋을 고쳤습니다. 자동 노출이 빛이 드문 곳에서 너무 적은 화소로 쟀습니다. 튀는 점 제한이 튀는 점과 함께 보통의 간접광까지 잘랐습니다. 이제 유리·거울·날카로운 광택을 거친 빛에만 그대로 걸리고, 고르게 튄 간접광은 값의 100배까지 둡니다. 노이즈 측정이 아직 빛을 받지 못한 화소를 다 된 것으로 보았습니다. 12,000표본 기준 그림과 견준 밝기: 0.55 → 1.00, 0.37 → 1.00, 0.04 → 1.00.
- A render stopped or finished early was up to 30% darker in the part of the image that is not denoised (Denoise Amount below 100%), because the 2x image was scaled down with a weight that darkens noisy pixels. Fixed.
  도중에 멈추거나 일찍 끝낸 렌더에서, 노이즈를 제거하지 않고 섞는 부분(디노이즈 양이 100%보다 작을 때)이 최대 30% 어두웠습니다. 2배 이미지를 줄일 때 노이즈가 있는 화소를 어둡게 만드는 가중치 때문이었고, 고쳤습니다.
- Starting the real-time render from the BLACK BOX RENDER window no longer flashes the 3ds Max render window and progress dialog. Reading the scene shows its progress in the status line of the render window.
  BLACK BOX RENDER 창에서 실시간 렌더를 시작할 때 3ds Max의 렌더 창과 진행 창이 떴다가 사라지지 않습니다. 장면을 읽는 진행은 렌더 창의 상태 줄에 보입니다.
- Render Again after a real-time render uses the size, supersampling and channels of the scene, not the reduced real-time ones. Adaptive sampling no longer costs about 10% when nearly every tile still needs samples.
  실시간 렌더 뒤의 다시 렌더가 실시간용으로 낮춘 값이 아니라 장면의 크기, 슈퍼샘플링, 채널로 렌더합니다. 적응형 표본이 거의 모든 타일을 계산해야 할 때 10%쯤 느려지던 것을 없앴습니다.

## 0.1.0

- Five LUTs (Cinema Teal Orange, Film Warm, Bleach Bypass, Commercial Clean, Vlog Soft) and five IES files for interiors (Spot 15, Downlight 36, Flood 60, Scallop, Wall Up Down) come with the renderer. The LUTs are at the top of the LUT list and Choose IES File... opens the IES folder first. All ten are made by formula in `tools/stock.py`.
  기본 LUT 5개(Cinema Teal Orange, Film Warm, Bleach Bypass, Commercial Clean, Vlog Soft)와 인테리어용 IES 5개(Spot 15, Downlight 36, Flood 60, Scallop, Wall Up Down)를 함께 넣었습니다. LUT는 목록 맨 위에 보이고, IES 파일 고르기 창은 기본 IES 폴더에서 열립니다. 열 개 모두 `tools/stock.py`가 식으로 계산해 만든 것입니다.
- GI renderer for 3ds Max 2023 to 2027: GPU (OptiX) and CPU (Embree), real-time and final render, AI denoise.
  3ds Max 2023~2027용 GI 렌더러: GPU(OptiX)와 CPU(Embree), 실시간 렌더와 최종 렌더, AI 노이즈 제거.
- BlackBoxMtl, BlackBoxBitmap, BlackBoxRaySwitch, BlackBoxMatte, BlackBoxLight, BlackBoxSun, BlackBoxCamera, BlackBoxScatter, BlackBoxDecal, BlackBoxClip, BlackBoxProxy, BlackBoxMask.
- V-Ray and Corona scene conversion, including dome and environment HDRI, bitmaps, proxies and instanced lights.
  V-Ray·Corona 장면 변환(돔과 환경 HDRI, 비트맵, 프록시, 인스턴스 조명 포함).
- Forest Pack objects convert to BlackBoxScatter with every place kept, so the scene opens without Forest Pack. BlackBoxScatter gains the Placed pattern, Stretch, Sizes for each object and a height range.
  Forest Pack 물체를 놓인 자리 그대로 BlackBoxScatter로 바꿔 Forest Pack 없이도 장면이 열립니다. BlackBoxScatter에 고정 배치, 키 늘림, 물체별 크기, 높이 범위가 생겼습니다.
- A scene with Forest Pack objects opened in a 3ds Max without Forest Pack: BLACK BOX RENDER offers to turn them into BlackBoxScatter, scattered again from the Forest Pack settings (objects, surfaces, areas, amount, size, turn, slope, collision, clusters). `BlackBoxRender.convertForest` does the same from a script.
  Forest Pack이 없는 3ds Max에서 Forest Pack 장면을 열면 BlackBoxScatter로 바꿀지 묻고, Forest Pack의 설정(물체, 표면, 영역, 양, 크기, 회전, 경사, 겹침, 무리)으로 다시 뿌립니다. 스크립트에서는 `BlackBoxRender.convertForest`로 같은 일을 합니다.
- V-Ray and Corona decals convert to BlackBoxDecal (size, depth, bend, order, mask, back side, include / exclude list) with the scene or the selected objects, and decals that are not converted are rendered as they are. BlackBoxDecal gains "Leave out the objects in the list". Corona decals are read only where Corona is installed.
  V-Ray·Corona 데칼이 장면 변환과 선택된 물체 변환에서 BlackBoxDecal로 바뀝니다(크기, 깊이, 굽힘, 순서, 마스크, 뒷면, 넣을 물체·뺄 물체 목록). 바꾸지 않은 데칼도 그대로 렌더됩니다. BlackBoxDecal에 "목록의 물체는 빼기"가 생겼습니다. Corona 데칼은 Corona가 설치된 곳에서만 읽습니다.
- BlackBoxLight: the views show only the shape and the direction arrow. "Show size and angle in views" (off by default) brings back the strength length and the spread lines.
  BlackBoxLight: 뷰에는 모양과 방향 화살표만 보입니다. "뷰에 크기와 각도 표시"(기본 꺼짐)를 켜면 세기 길이와 퍼지는 각도 선이 다시 보입니다.
- Render window: the lights of the picked light layer are highlighted in the list and drawn in green in the 3ds Max views.
  렌더 창: 고른 조명 레이어의 조명이 목록에서 강조되고 3ds Max 뷰에서 초록으로 그려집니다.
- New map BlackBoxAutoTile: hides the repeat of a tiling map by laying pieces of it at random places and turns with soft, fading edges. "All directions XYZ" needs no UVs: a flat object is covered on its plane, a solid object from every side.
  새 맵 BlackBoxAutoTile: 맵 조각을 불규칙한 자리와 각도로 놓고 가장자리를 투명하게 흐려 섞어서 타일 반복을 없앱니다. "XYZ 모든 방향"은 UV 없이 평면 물체는 그 평면에, 입체 물체는 모든 방향에서 입힙니다.
- Korean interface: picking objects is now called "선택" everywhere (물체 선택, 눌러서 선택).
  한글 화면: 물체를 고르는 글을 모두 "선택"으로 맞췄습니다(물체 선택, 눌러서 선택).
- BlackBoxMultiTex: "Use" picks all checked slots or one slot only.
  BlackBoxMultiTex: "Use"에서 체크한 칸을 모두 쓸지 한 칸만 쓸지 고릅니다.
- Render Setup: "Show the Render Window" button at the top of the Renderer tab.
  렌더 설정: Renderer 탭 맨 위에 "렌더 창 보기" 단추가 생겼습니다.
- Warning and question boxes follow the language of the render window, their buttons too (OK, Cancel, Yes, No), also for the menu commands and when no panel has been opened yet.
  경고창과 묻는 창이 렌더 창의 언어를 따릅니다. 단추(확인, 취소, 예, 아니요)도 같이 바뀌고, 메뉴 명령의 창과 패널을 한 번도 열지 않았을 때의 창도 마찬가지입니다.
- Setup window: sizes follow the Windows display scale. At 150% the text box grew twice and covered the progress text and the buttons; a window larger than the screen is made smaller.
  설치 화면: 크기가 Windows 화면 배율을 따릅니다. 150%에서 글 상자만 두 번 커져 진행 글과 단추를 덮던 문제를 고쳤고, 창이 화면보다 크면 줄여서 띄웁니다.
- BlackBoxScatter: clicking a scattered object selects the scatter. Ten more patterns (Grid, Staggered, Zigzag, Hexagons, Honeycomb, Irregular, Clumps, Rings, Spiral, Waves) chosen by picture, objects along splines with spacing and direction, group shapes with noise size and soft borders, an overlap percentage, size and amount changes near the edges, and turning in steps or by listed angles.
  BlackBoxScatter: 놓인 물체를 클릭하면 스캐터가 선택됩니다. 그림으로 고르는 배치 10가지(격자, 엇갈림, 지그재그, 육각, 벌집, 불규칙, 무더기, 동심원, 나선, 물결), 스플라인을 따라 놓기(간격과 방향), 무리의 모양·굴곡 크기·부드러운 경계, 겹침 허용 %, 경계 근처의 크기·양 변화, 단계별·적은 각도별 회전을 더했습니다.
- BlackBoxScatter: an empty slot among the objects to scatter leaves its share of the places bare (bare patches with Groups on). The list shows each share in %, and the amount of the picked line has its own field.
  BlackBoxScatter: 뿌릴 물체에 빈 자리를 넣으면 그 몫만큼 자리가 빕니다(무리 짓기를 켜면 빈 땅이 됩니다). 목록에 물체마다의 몫이 %로 보이고, 고른 줄의 양을 따로 정할 수 있습니다.
- Converting the whole scene also replaces old materials and maps kept only in the Material Editor, so the saved file no longer asks for those plugins.
  장면 전체를 바꾸면 재질 편집기에만 남아 있던 옛 재질과 맵도 바뀌어, 저장한 파일이 그 플러그인을 더 찾지 않습니다.
- Panel labels and notes are no longer cut off in English or Korean.
  패널의 이름표와 안내 글이 영어와 한글 모두 잘리지 않습니다.
- Render window: post corrections, light list and light layers, render channels, mask layers, PNG / PSD / EXR saving, AI Render.
  렌더 창: 보정, 조명 목록과 조명 레이어, 렌더 채널, 마스크 레이어, PNG / PSD / EXR 저장, AI 렌더.
- Korean and English interface; the setup window opens in Korean with a button for English.
  한국어·영어 화면. 설치 창은 한글로 열리고 영어 단추가 있습니다.
- EXR textures and HDRI files are read directly, so every render of a 3ds Max session gets the same values.
  EXR 텍스처와 HDRI를 직접 읽어, 3ds Max를 켠 동안 몇 번을 렌더해도 같은 값이 나옵니다.
- Update notice in the render window, with download and start of the new setup file.
  렌더 창의 업데이트 안내와 새 설치 파일 받기·실행.
- About information (creator, links, copyright) in the render window, the files and the documents.
  만든 사람·연결 주소·저작권 표시를 렌더 창, 파일 정보, 문서에 넣었습니다.
- User guide with pictures: every panel, the render window tabs and example renders.
  사용 설명서에 그림을 넣었습니다: 모든 패널, 렌더 창의 탭, 예시 렌더.
