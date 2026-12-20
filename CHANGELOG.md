# Changes / 바뀐 점

## 0.1.0 (work in progress / 만드는 중)

- GI renderer for 3ds Max 2023 to 2027: GPU (OptiX) and CPU (Embree), real-time and final render, AI denoise.
  3ds Max 2023~2027용 GI 렌더러: GPU(OptiX)와 CPU(Embree), 실시간 렌더와 최종 렌더, AI 노이즈 제거.
- BlackBoxMtl, BlackBoxBitmap, BlackBoxRaySwitch, BlackBoxMatte, BlackBoxLight, BlackBoxSun, BlackBoxCamera, BlackBoxScatter, BlackBoxDecal, BlackBoxClip, BlackBoxProxy, BlackBoxMask.
- V-Ray and Corona scene conversion, including dome and environment HDRI, bitmaps, proxies and instanced lights.
  V-Ray·Corona 장면 변환(돔과 환경 HDRI, 비트맵, 프록시, 인스턴스 조명 포함).
- Forest Pack objects convert to BlackBoxScatter with every place kept, so the scene opens without Forest Pack. BlackBoxScatter gains the Placed pattern, Stretch, Sizes for each object and a height range.
  Forest Pack 물체를 놓인 자리 그대로 BlackBoxScatter로 바꿔 Forest Pack 없이도 장면이 열립니다. BlackBoxScatter에 고정 배치, 키 늘림, 물체별 크기, 높이 범위가 생겼습니다.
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
