#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/input/Actions.h"
#include "mealkit/loc/Strings.h"

#include <array>
#include <string>

// View models for game screen UI (mealkit/ui/Ui.h). The view side fills state → view model every frame, and assets/ui/*.ui binds by field name.
namespace fusetag {

inline constexpr mealkit::u32 kHerbCells = 6; // herbs in tables/herbs.table: the top bar has one cell for each, in table order

MEALKIT_STRUCT(ChatLineVm) {
    MEALKIT_FIELD(std::string, name, {}, "보낸 사람");
    MEALKIT_FIELD(std::string, text, {}, "내용");
};

// One card of the top bar (docs/IMPROVEMENTS_2026-12-09b.md 3.1): seats 1..8 in order (a role change doesn't move a card), the character's
// portrait, nickname and, for survivors, the six herbs in the herb table's order. No state is written out: the frame and portrait show it.
// u<k> = herb k isn't needed by this survivor (gray), p<k> = needed, not yet obtained (outline in its color), h<k> = obtained (filled).
// The UI has no nested lists, so the six cells are plain fields.
MEALKIT_STRUCT(BarCardVm) {
    MEALKIT_FIELD(std::string, name, {}, "닉네임");
    MEALKIT_FIELD(std::string, portrait, {}, "초상화 (assets/ui/portraits/<폼>.png, 탈출하면 고른 석상; art/blender/render_portraits.py)");
    MEALKIT_FIELD(bool, tagger, false, "술래 (보라 테두리, 술래 폼 초상화)");
    MEALKIT_FIELD(bool, showHerbs, false, "약초 칸을 보임 (생존자, 탈출)");
    MEALKIT_FIELD(bool, showAbility, false, "능력 아이콘을 보임 (술래)");
    MEALKIT_FIELD(std::string, abilityIcon, {}, "술래 능력 아이콘");
    MEALKIT_FIELD(bool, escaped, false, "탈출 (회색으로 어둡게, 큰 기울인 순위가 덮음)");
    MEALKIT_FIELD(std::string, order, {}, "탈출 순위 (#1, #2 ...)");
    MEALKIT_FIELD(bool, plain, false, "다른 생존자 (기본 테두리)");
    MEALKIT_FIELD(bool, healthy, false, "건강한 생존자");
    MEALKIT_FIELD(bool, vulnerable, false, "취약 (금 간 테두리)");
    MEALKIT_FIELD(bool, downed, false, "기절 (기울어진 초상화)");
    MEALKIT_FIELD(bool, you, false, "나 (하늘색 테두리; 술래면 보라 테두리 아래 하늘색 표시)");
    MEALKIT_FIELD(bool, youTagger, false, "내가 술래 (하늘색 작은 표시)");
    MEALKIT_FIELD(bool, u0, false, "필요 없음(회색) 1번 약초 칸");
    MEALKIT_FIELD(bool, u1, false, "필요 없음(회색) 2번 약초 칸");
    MEALKIT_FIELD(bool, u2, false, "필요 없음(회색) 3번 약초 칸");
    MEALKIT_FIELD(bool, u3, false, "필요 없음(회색) 4번 약초 칸");
    MEALKIT_FIELD(bool, u4, false, "필요 없음(회색) 5번 약초 칸");
    MEALKIT_FIELD(bool, u5, false, "필요 없음(회색) 6번 약초 칸");
    MEALKIT_FIELD(bool, p0, false, "필요함(테두리) 1번 약초 칸");
    MEALKIT_FIELD(bool, p1, false, "필요함(테두리) 2번 약초 칸");
    MEALKIT_FIELD(bool, p2, false, "필요함(테두리) 3번 약초 칸");
    MEALKIT_FIELD(bool, p3, false, "필요함(테두리) 4번 약초 칸");
    MEALKIT_FIELD(bool, p4, false, "필요함(테두리) 5번 약초 칸");
    MEALKIT_FIELD(bool, p5, false, "필요함(테두리) 6번 약초 칸");
    MEALKIT_FIELD(bool, h0, false, "얻음(채움) 1번 약초 칸");
    MEALKIT_FIELD(bool, h1, false, "얻음(채움) 2번 약초 칸");
    MEALKIT_FIELD(bool, h2, false, "얻음(채움) 3번 약초 칸");
    MEALKIT_FIELD(bool, h3, false, "얻음(채움) 4번 약초 칸");
    MEALKIT_FIELD(bool, h4, false, "얻음(채움) 5번 약초 칸");
    MEALKIT_FIELD(bool, h5, false, "얻음(채움) 6번 약초 칸");
};

// One of my perks (bottom left, like DbD's perk row) or, for a tagger, its set's ability first. Perks that exhaust, and the ability, show the cooldown pie
MEALKIT_STRUCT(PerkChipVm) {
    MEALKIT_FIELD(std::string, name, {}, "퍽 이름");
    MEALKIT_FIELD(std::string, icon, {}, "퍽 아이콘 (assets/ui/icons/perk_<id>.png, art/ui/make_perk_icons.py)");
    MEALKIT_FIELD(mealkit::Color, color, {}, "종류 색 (술래 / 기동력 / 변수)");
    MEALKIT_FIELD(bool, working, false, "지금 내 역할에서 작동함");
    MEALKIT_FIELD(bool, notWorking, true, "작동하지 않음 (회색)");
    MEALKIT_FIELD(bool, cooling, false, "쿨타임(탈진) 중: 원형 표시를 보임");
    MEALKIT_FIELD(std::string, cdFrame, {}, "쿨타임 원형 프레임 (assets/ui/icons/cd_NN.png, 시계 방향으로 걷힌다)");
    MEALKIT_FIELD(std::string, cdText, {}, "남은 초");
};

// One icon on the minimap: where it sits in the map frame (screen units from its top left corner, already centered on the icon), and how it looks
MEALKIT_STRUCT(MapDotVm) {
    MEALKIT_FIELD(mealkit::f32, x, 0.0f, "왼쪽 위에서 가로 위치 (아이콘 중심 기준으로 보정됨)");
    MEALKIT_FIELD(mealkit::f32, y, 0.0f, "왼쪽 위에서 세로 위치");
    MEALKIT_FIELD(mealkit::f32, scale, 1.0f, "크기 배율 (아이콘 기본 24 화면 단위)");
    MEALKIT_FIELD(mealkit::Color, color, {}, "색");
    MEALKIT_FIELD(std::string, icon, {}, "아이콘 (assets/ui/icons/map_*.png, herb_*.png)");
    MEALKIT_FIELD(mealkit::f32, opacity, 1.0f, "불투명도 (시야에서 벗어나면 서서히 사라진다)");
    MEALKIT_FIELD(bool, up, false, "내 층보다 위에 있음 (작은 위 화살표)");
    MEALKIT_FIELD(bool, down, false, "내 층보다 아래에 있음 (작은 아래 화살표)");
};

// A loud noise notification on a tagger's screen (through walls): screen position in the 1920 x 1080 board, fading over its life
MEALKIT_STRUCT(NoiseVm) {
    MEALKIT_FIELD(mealkit::f32, x, 0.0f, "가로 위치 (중심 기준으로 보정됨)");
    MEALKIT_FIELD(mealkit::f32, y, 0.0f, "세로 위치");
    MEALKIT_FIELD(mealkit::f32, opacity, 1.0f, "불투명도");
    MEALKIT_FIELD(mealkit::f32, scale, 1.0f, "크기 (나자마자 퍼진다)");
};

// A bubble rising from the cauldron's liquid on the stirring stage (one per stretch of stirring)
MEALKIT_STRUCT(BubbleVm) {
    MEALKIT_FIELD(mealkit::f32, x, 0.0f, "가로 위치 (무대 왼쪽 위 기준, 중심 보정됨)");
    MEALKIT_FIELD(mealkit::f32, y, 0.0f, "세로 위치");
    MEALKIT_FIELD(mealkit::f32, opacity, 1.0f, "불투명도");
    MEALKIT_FIELD(mealkit::f32, scale, 1.0f, "크기");
    MEALKIT_FIELD(mealkit::Color, color, {}, "색");
};

// assets/ui/hud.ui. The chat fields are filled by the screen flow (app/Flow.cpp)
MEALKIT_VIEWMODEL(HudVm) {
    MEALKIT_FIELD(bool, endgame, false, "막판 단축됨");
    MEALKIT_FIELD(mealkit::u32, countdown, 0, "시작 카운트다운 (초, 0이면 없음)");
    MEALKIT_LIST(BarCardVm, bar, 8, "상단 바 (자리 1~8 순)");
    MEALKIT_LIST(NoiseVm, noises, 8, "큰 소리 알림 (술래에게만, 벽 너머로)");
    MEALKIT_LIST(BubbleVm, bubbles, 24, "가마솥 무대: 저을 때 올라오는 방울");
    MEALKIT_FIELD(bool, mapShow, false, "미니맵 보임");
    MEALKIT_FIELD(mealkit::f32, mapX, 0.0f, "미니맵 그림 가로 위치 (나를 가운데로)");
    MEALKIT_FIELD(mealkit::f32, mapY, 0.0f, "미니맵 그림 세로 위치");
    MEALKIT_LIST(MapDotVm, mapDots, 40, "미니맵 아이콘 (약초 수급처, 가마솥, 시야 안의 사람, 나 순: 뒤에 오는 것이 위에 그려진다)");
    MEALKIT_FIELD(std::string, mapImage, {}, "미니맵 그림 (내가 있는 층: ui/minimap_b1..f3.png)");
    MEALKIT_FIELD(bool, mapOnB1, false, "지하에 있음 (층 표시)");
    MEALKIT_FIELD(bool, mapOnF1, false, "지상에 있음");
    MEALKIT_FIELD(bool, mapOnF2, false, "2층에 있음");
    MEALKIT_FIELD(bool, mapOnF3, false, "3층에 있음");
    MEALKIT_FIELD(bool, bigMap, false, "큰 지도 (Tab을 누르고 있는 동안)");
    MEALKIT_FIELD(std::string, bigMapImage, {}, "큰 지도 그림 (보고 있는 층)");
    MEALKIT_LIST(MapDotVm, bigDots, 40, "큰 지도 아이콘 (보고 있는 층 기준 위·아래 표시)");
    MEALKIT_FIELD(mealkit::f32, bigThumbB1, 0.4f, "큰 지도 옆 층 그림 불투명도 (보고 있는 층이 1)");
    MEALKIT_FIELD(mealkit::f32, bigThumbF1, 0.4f, "");
    MEALKIT_FIELD(mealkit::f32, bigThumbF2, 0.4f, "");
    MEALKIT_FIELD(mealkit::f32, bigThumbF3, 0.4f, "");
    MEALKIT_FIELD(std::string, heartIcon, {}, "심장 아이콘 (단계별 룬 1~3개: ui/icons/heart_N.png)");
    MEALKIT_FIELD(bool, playing, false, "판 진행 중");
    MEALKIT_FIELD(bool, meTagger, false, "나는 술래");
    MEALKIT_FIELD(bool, meSurvivor, false, "나는 생존자");
    MEALKIT_FIELD(mealkit::f32, progress, 0.0f, "진행 링 (0~1: 교체, 치료, 내 회복)");
    MEALKIT_FIELD(bool, showProgress, false, "진행 링 보임");
    MEALKIT_FIELD(std::string, progressLabel, {}, "진행 링 이름");
    MEALKIT_FIELD(mealkit::f32, attackReady, 1.0f, "술래 공격 준비 (0~1)");
    MEALKIT_FIELD(std::string, perks, {}, "지금 작동하는 퍽 이름들");
    MEALKIT_LIST(PerkChipVm, perkChips, 4, "내 퍽 3개 (술래, 기동력, 변수 순), 술래면 맨 앞에 세트 능력");
    MEALKIT_FIELD(std::string, survivorsLeft, {}, "남은 생존자 문구");
    MEALKIT_FIELD(mealkit::f32, edgeTagger, 0.0f, "술래 가장자리 보라 그라데이션 불투명도 (역할이 바뀐 순간 번쩍)");
    MEALKIT_FIELD(mealkit::f32, edgeSurvivor, 0.0f, "생존자 가장자리 하늘색 그라데이션 불투명도");
    MEALKIT_FIELD(mealkit::f32, edgeEscaped, 0.0f, "탈출한 순간 금색 가장자리 (한 번 번쩍이고 사라짐)");
    MEALKIT_FIELD(mealkit::f32, terror, 0.0f, "가까운 단계에서만 가장자리 붉은 맥동 (0~1, 심장 박동에 맞춤)");
    MEALKIT_FIELD(bool, hidden, false, "캐비닛 안 (문틈 오버레이)");
    MEALKIT_FIELD(mealkit::f32, slatsX, 0.0f, "문틈 오버레이 가로 이동 (둘러보는 반대쪽, 1080p 단위)");
    MEALKIT_FIELD(mealkit::f32, slatsY, 0.0f, "문틈 오버레이 세로 이동");
    MEALKIT_FIELD(bool, heart, false, "심장 보임 (공포 반경 안의 생존자)");
    MEALKIT_FIELD(mealkit::f32, heartScale, 1.0f, "심장 크기 (단계 + 박동)");
    MEALKIT_FIELD(mealkit::f32, heartOpacity, 1.0f, "심장 불투명도 (단계)");
    MEALKIT_FIELD(std::string, setName, {}, "내 캐릭터 세트 폼 이름");
    MEALKIT_FIELD(mealkit::f32, stir, 0.0f, "가마솥 개인 진행 (0~1)");
    MEALKIT_FIELD(bool, showStir, false, "가마솥 진행 보임 (약초를 다 모았거나 진행이 있음)");
    // Interaction prompts (bottom center): key + action for the primary button and for Space. Gray with a reason when it can't be done
    MEALKIT_FIELD(bool, prompt1, false, "첫 번째 프롬프트 보임 (주 버튼)");
    MEALKIT_FIELD(std::string, prompt1Key, {}, "첫 번째 프롬프트 키 이름");
    MEALKIT_FIELD(bool, prompt1Mouse, false, "첫 번째 프롬프트가 마우스 버튼 (글자 대신 그림)");
    MEALKIT_FIELD(std::string, prompt1Icon, {}, "첫 번째 프롬프트 마우스 그림 경로");
    MEALKIT_FIELD(std::string, prompt1Text, {}, "첫 번째 프롬프트 행동 이름");
    MEALKIT_FIELD(bool, prompt1Blocked, false, "첫 번째 프롬프트를 지금은 할 수 없음");
    MEALKIT_FIELD(bool, prompt2, false, "두 번째 프롬프트 보임 (Space)");
    MEALKIT_FIELD(std::string, prompt2Key, {}, "두 번째 프롬프트 키 이름");
    MEALKIT_FIELD(bool, prompt2Mouse, false, "두 번째 프롬프트가 마우스 버튼 (글자 대신 그림)");
    MEALKIT_FIELD(std::string, prompt2Icon, {}, "두 번째 프롬프트 마우스 그림 경로");
    MEALKIT_FIELD(std::string, prompt2Text, {}, "두 번째 프롬프트 행동 이름");
    MEALKIT_FIELD(bool, prompt2Blocked, false, "두 번째 프롬프트를 지금은 할 수 없음");
    // Stirring (docs/IMPROVEMENTS_2026-12-09b.md 4.2): the arrow shows which way to circle; it turns gold during a reverse check
    MEALKIT_FIELD(bool, stirring, false, "젓는 중 (방향 화살표 보임)");
    MEALKIT_FIELD(bool, stirCw, false, "시계 방향으로 저어야 함");
    MEALKIT_FIELD(bool, stirCcw, false, "반시계 방향으로 저어야 함");
    MEALKIT_FIELD(bool, stirGood, false, "제대로 젓는 중 (진행됨)");
    MEALKIT_FIELD(bool, stirFast, false, "너무 빠름 (넘쳐서 진행 안 됨)");
    MEALKIT_FIELD(bool, skill, false, "반대로 돌리기 체크 중 (방향이 뒤집힘)");
    MEALKIT_FIELD(bool, skillWarn, false, "반대로 돌리기 예고 (곧 뒤집힘)");
    MEALKIT_FIELD(bool, stirCheck, false, "예고 또는 체크 중 (화살표 금색)");
    MEALKIT_FIELD(mealkit::f32, skillLeft, 0.0f, "반대로 돌릴 남은 시간 (1~0)");
    MEALKIT_FIELD(bool, stirPaused, false, "체크 실패로 멈춤 (거품)");
    // The 2D stirring stage (docs/IMPROVEMENTS_2026-12-09c/06_CAULDRON.md 3): the cauldron from above, the ladle where the mouse put it
    MEALKIT_FIELD(bool, stage, false, "가마솥 무대 보임 (젓는 중)");
    MEALKIT_FIELD(mealkit::f32, ladleX, 0.0f, "막대 위치 (무대 왼쪽 위에서, 그림 중심 보정됨)");
    MEALKIT_FIELD(mealkit::f32, ladleY, 0.0f, "");
    MEALKIT_FIELD(mealkit::Color, liquidColor, {}, "물약 색 (진행에 따라 탁한 초록 → 맑은 보라)");
    MEALKIT_FIELD(bool, stageHint, false, "처음 저을 때 반투명 커서가 원을 그려 보여 줌 (글자 없음)");
    MEALKIT_FIELD(mealkit::f32, hintX, 0.0f, "");
    MEALKIT_FIELD(mealkit::f32, hintY, 0.0f, "");
    MEALKIT_FIELD(bool, meEscaped, false, "나는 탈출함");
    MEALKIT_FIELD(bool, choosingStatue, false, "조형물 고르는 중");
    MEALKIT_FIELD(std::string, statue0, {}, "조형물 후보 1");
    MEALKIT_FIELD(std::string, statue1, {}, "조형물 후보 2");
    MEALKIT_FIELD(std::string, statue2, {}, "조형물 후보 3");
    MEALKIT_FIELD(mealkit::u32, statueSeconds, 0, "조형물 고르기 남은 초");
    MEALKIT_FIELD(bool, matchOver, false, "판 결과 중");
    MEALKIT_LIST(ChatLineVm, chat, 5, "채팅 (최근, 잠시 보인다)");
    MEALKIT_FIELD(bool, chatOpen, false, "채팅을 치는 중");
    MEALKIT_FIELD(std::string, chatDraft, {}, "보낼 채팅 (글자 입력)");
};

using SeatNames = std::array<std::string, mealkit::session::kMaxPlayers>;

// View-only memory of the HUD between frames (not in the simulation): how visible each other player is on the minimap (fades 0.5 s),
// the heart's beat phase, and the role edge's flash
struct HudViewState {
    std::array<mealkit::f32, mealkit::session::kMaxPlayers> seen{};
    mealkit::f32 beat = 0.0f;     // heart beat phase (0..1, a beat at 0)
    int role = -1;                // my role last frame (-1 none)
    mealkit::f32 edgeFlash = 0.0f; // 1 when my role just changed, down to 0 over edgeFlashSeconds
    mealkit::f32 edgeTagger = 0.0f; // the purple edge shown last frame (fades out after turning back into a survivor)
    int mapLevel = 1;               // the level I stand on (0 catacombs .. 3 top), kept while on a stair (hysteresis)
    int bigLevel = -1;              // the level the big map shows (-1 closed: it opens on mine, the wheel turns it)
};

// State → HUD (every frame). local = my player slot, dt = view seconds since the last call (for the minimap fades)
void fillHud(const World& world, u32 local, const SeatNames& names, const mealkit::loc::Strings& strings, const mealkit::input::Actions& actions,
             const ViewTuning& look, mealkit::f32 dt, HudViewState& state, HudVm& vm);
// Markers placed in the world through the camera (viewProj from the frame): loud noises for a tagger. No nicknames over heads
// (docs/IMPROVEMENTS_2026-12-09c/07_QUEST_UI.md 3)
void fillWorldMarks(const World& world, u32 local, const mealkit::Mat4& viewProj, HudVm& vm);
// The key shown for an input action (its first binding on the device last used: "LMB", "Space", "RT" ...)
std::string bindingLabel(const mealkit::input::Actions& actions, std::string_view action);

} // namespace fusetag
