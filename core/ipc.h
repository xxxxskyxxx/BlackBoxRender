// 3ds Max 플러그인과 SkyGI.exe 사이의 규약. 이름 있는 파이프로 명령을, 공유메모리로 장면과 결과를 주고받는다.
#pragma once
#include <windows.h>
#include "sgs_format.h"
#define SGI_PIPE_FMT L"\\\\.\\pipe\\SkyGI_%lu"
#define SGI_MAGIC 0x49474753u
enum IpcCmd : uint32_t { IC_PING = 0, IC_RENDER, IC_PREVIEW, IC_INTERACTIVE, IC_CANCEL, IC_SHOW, IC_GETPOST, IC_QUIT, IC_STATUS, IC_LIVE, IC_LIVECAM, IC_LIVESTOP, IC_SIZE, IC_GETMIX, IC_SETMIX, IC_LANG, IC_MASKSEL, IC_NOTE, IC_SELECTION, IC_SETPOST };
// SETPOST: 장면에 저장된 보정값(SgPost)을 공유메모리로 보내 창에 바로 적용한다
// SELECTION: 창이 CC_SELSYNC로 부탁한 동안, 3ds Max의 선택이 바뀔 때마다 MASKSEL과 같은 목록을 보낸다. 선택된 물체만 렌더할 때 쓴다
// NOTE: 3ds Max가 장면을 읽는 동안 하는 일(map에 영어 글)과 진행(size 0~1000)을 렌더 창의 상태 줄에 보인다. size가 1000보다 크면 지운다. 답의 w는 렌더 창이 보이는지
// MASKSEL: 3ds Max에서 고른 물체 목록("핸들 이름" 한 줄씩)을 공유메모리로 보낸다. 창이 CC_MASKSEL로 부탁했을 때 답한다
// GETMIX: 조명 믹스 글을 공유메모리(크기 size)에 받는다. SETMIX: 공유메모리의 글로 바꾼다(size 0이면 비운다)
// LANG: 화면 글을 size가 1이면 한국어, 0이면 영어로. 창에서 바꾸면 CC_LANG(lParam 같음)으로 3ds Max에 알린다
// LIVE: 실시간 렌더에 쓸 장면, LIVECAM: 카메라만(공유메모리에 SgCamera), SIZE: size = 가로<<32 | 세로. 창에서 3ds Max로는 창 메시지를 보낸다
#define SGI_WM_CTL (WM_APP + 70)
enum CtlCmd : uint32_t { CC_LIVE = 1, CC_STOP, CC_FINAL, CC_SIZE, CC_SELECT, CC_LANG, CC_MASKSEL, CC_PICK /* lParam 0 선택 비움, -1 끝, 나머지 노드 핸들을 선택에 더함 */, CC_MARK /* 고른 조명 레이어의 조명을 뷰에서 다른 색으로: lParam 0 비움, -1 끝, 나머지 조명 노드 번호 */, CC_SELSYNC /* lParam 1이면 선택을 계속 알려 달라, 0이면 그만 */ }; // wParam. SIZE의 lParam = 가로<<16 | 세로, SELECT의 lParam = 조명 노드 번호
enum IpcFlags : uint32_t { IF_SCENEPOST = 1, IF_NORESULT = 2, IF_FINAL_FRAME = 4, IF_NOWINDOW = 8, IF_SEQ = 16 }; // SCENEPOST: 장면에 저장된 보정값을 창에 적용. SEQ: 애니메이션의 한 프레임
enum IpcMsgType : uint32_t { IM_STATUS = 1, IM_DONE, IM_ERROR, IM_NEEDDATA };       // NEEDDATA: 캐시가 달라 전체 데이터를 다시 보내야 함
struct IpcReq { uint32_t magic, version, cmd, flags; uint64_t size; wchar_t map[64]; };
struct IpcMsg { uint32_t type; int32_t spp; float progress, noise; double seconds; int32_t w, h; uint64_t size; wchar_t map[64]; char text[512]; int32_t cancelled; float exposure; SgPost post; };
// 결과 공유메모리: float4[w*h]. 보정까지 끝난 색을 선형으로 되돌린 값(3ds Max가 저장할 때 감마를 붙인다)
static inline bool ipcRead(HANDLE h, void* p, DWORD n) { char* c = (char*)p; while (n) { DWORD g = 0; if (!ReadFile(h, c, n, &g, nullptr) || !g) return false; c += g; n -= g; } return true; }
static inline bool ipcWrite(HANDLE h, const void* p, DWORD n) { const char* c = (const char*)p; while (n) { DWORD g = 0; if (!WriteFile(h, c, n, &g, nullptr) || !g) return false; c += g; n -= g; } return true; }
