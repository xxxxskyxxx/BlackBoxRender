# Changes / 바뀐 점

## 0.1.0 (work in progress / 만드는 중)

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
