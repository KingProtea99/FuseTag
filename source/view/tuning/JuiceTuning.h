#pragma once

#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

namespace fusetag {

using mealkit::Color;
using mealkit::f32;
using mealkit::u32;
using mealkit::Vec3;

// Game feel (view/Juice.cpp). Spring impulses are in "scale per second": a kick of 4 squashes by about 0.3 at the bottom.
MEALKIT_STRUCT(JuiceTuning) {
    // Squash and stretch (y scale; x and z keep the volume)
    MEALKIT_FIELD(f32, squashFrequency, 5.0f, "스쿼시 스프링 진동수 (Hz)");
    MEALKIT_FIELD(f32, squashDamping, 0.3f, "스쿼시 스프링 감쇠 (1이면 출렁임 없음)");
    MEALKIT_FIELD(f32, jumpKick, -3.0f, "점프 순간 찌그러짐 (충격)");
    MEALKIT_FIELD(f32, airStretch, 0.025f, "공중 상승 속도당 늘어남 (m/s당)");
    MEALKIT_FIELD(f32, airStretchMax, 0.25f, "공중 늘어남 최대");
    MEALKIT_FIELD(f32, landKick, -0.45f, "착지 낙하 속도당 찌그러짐 (m/s당 충격)");
    MEALKIT_FIELD(f32, landKickMax, -7.0f, "착지 찌그러짐 최대 (충격)");
    MEALKIT_FIELD(f32, runStretch, 0.04f, "달릴 때 늘어남 (최고 속도에서)");
    MEALKIT_FIELD(f32, runSpeed, 9.0f, "늘어남과 시야각이 최대가 되는 속도 (m/s)");
    MEALKIT_FIELD(f32, bobHeight, 0.07f, "달릴 때 통통 튀는 높이 (m)");
    MEALKIT_FIELD(f32, bobCadence, 1.6f, "1m당 튀는 횟수");
    // Lean into acceleration
    MEALKIT_FIELD(f32, leanPerAccel, 0.02f, "가속도당 기울기 (rad, m/s²당)");
    MEALKIT_FIELD(f32, leanMax, 0.35f, "최대 기울기 (rad)");
    MEALKIT_FIELD(f32, leanFrequency, 4.0f, "기울기 스프링 진동수 (Hz)");
    MEALKIT_FIELD(f32, leanDamping, 0.45f, "기울기 스프링 감쇠");
    // Tag and hold
    MEALKIT_FIELD(f32, tagVictimKick, -7.0f, "잡힌 쪽 찌그러짐 (충격)");
    MEALKIT_FIELD(f32, tagVictimSpin, 25.0f, "잡힌 쪽 회전 (rad/s)");
    MEALKIT_FIELD(f32, tagTaggerKick, 5.0f, "넘겨준 쪽 늘어남 (충격)");
    MEALKIT_FIELD(f32, holdShake, 0.07f, "묶인 술래가 씩씩대는 크기");
    MEALKIT_FIELD(f32, holdShakeRate, 9.0f, "씩씩대는 빠르기 (회/초)");
    MEALKIT_FIELD(f32, holdEndKick, 6.0f, "묶임이 풀릴 때 튀어 오름 (충격)");
    MEALKIT_FIELD(f32, flashSeconds, 0.12f, "잡힐 때 하얗게 번쩍이는 시간 (초)");
    // Short lights and screen kicks
    MEALKIT_FIELD(f32, tagLightRange, 5.0f, "잡기 불빛 범위 (m)");
    MEALKIT_FIELD(Vec3, tagLight, (Vec3{5.0f, 4.5f, 3.0f}), "잡기 불빛 (선형 색 × 세기)");
    MEALKIT_FIELD(f32, tagLightSeconds, 0.15f, "잡기 불빛 시간 (초)");
    MEALKIT_FIELD(f32, fovRun, 9.0f, "달릴 때 넓어지는 시야각 (도, 걷기 속도 → 달리기 속도)");
    MEALKIT_FIELD(f32, fovSpeed, 16.0f, "기준 속도의 가속 비율을 넘어 최고 가속일 때 넓어지는 시야각 (도, fovRun 포함)");
    MEALKIT_FIELD(f32, speedEffectStart, 1.1f, "속도선·시야각이 시작되는 기준 속도 배율");
    MEALKIT_FIELD(f32, speedEffectFull, 1.5f, "속도선·시야각이 최대가 되는 기준 속도 배율");
    // Speed streaks (docs/IMPROVEMENTS_2026-12-09b.md 3.6): short light streaks in front of the camera, born at the screen's edges and flying past
    MEALKIT_FIELD(f32, streakRate, 48.0f, "속도선이 최대일 때 초당 생기는 줄기 수");
    MEALKIT_FIELD(f32, streakLife, 0.2f, "속도선 줄기 수명 (초)");
    MEALKIT_FIELD(f32, streakLength, 0.8f, "최대 속도에서 줄기 길이 (m)");
    MEALKIT_FIELD(f32, streakWidth, 0.012f, "줄기 굵기 (m)");
    MEALKIT_FIELD(f32, streakNear, 1.6f, "줄기가 생기는 카메라 앞 거리, 가까운 쪽 (m)");
    MEALKIT_FIELD(f32, streakFar, 4.5f, "줄기가 생기는 카메라 앞 거리, 먼 쪽 (m)");
    MEALKIT_FIELD(f32, streakClear, 0.55f, "화면 가운데 비워 두는 비율 (0~1, 시야를 가리지 않게; docs/IMPROVEMENTS_2026-12-09c/04_CAMERA_FX.md 1)");
    MEALKIT_FIELD(f32, streakSpeed, 14.0f, "줄기가 카메라 뒤로 날아가는 빠르기 (m/s)");
    MEALKIT_FIELD(f32, streakAlpha, 0.45f, "줄기 최대 불투명도");
    MEALKIT_FIELD(f32, fovTagKick, 60.0f, "잡기에 끼었을 때 시야각 충격 (도/초)");
    MEALKIT_FIELD(f32, fovFrequency, 4.0f, "시야각 스프링 진동수 (Hz)");
    MEALKIT_FIELD(f32, fovDamping, 0.5f, "시야각 스프링 감쇠");
    // Marker over a new tagger, afterimages of the one who just became a survivor
    MEALKIT_FIELD(Color, markerColor, (Color::rgb(255, 70, 50)), "새 술래 표시 색");
    MEALKIT_FIELD(f32, markerSize, 0.35f, "새 술래 표시 크기 (m)");
    MEALKIT_FIELD(f32, markerHeight, 0.75f, "머리 위 표시 높이 (m)");
    MEALKIT_FIELD(f32, markerSeconds, 0.9f, "새 술래 표시 시간 (초)");
    MEALKIT_FIELD(f32, ghostInterval, 0.05f, "잔상 간격 (초)");
    MEALKIT_FIELD(mealkit::u32, ghostCount, 5, "잔상 수");
    // Terror radius heart (3.7: no direction, like DbD's visual terror radius option) and the music tension range
    MEALKIT_FIELD(f32, tensionRange, 24.0f, "음악 긴장도가 오르기 시작하는 술래 거리 (m)");
    MEALKIT_FIELD(f32, chaseMusicHold, 5.0f, "추격이 끝난 뒤 추격 음악이 이만큼 더 이어지다 평소 음악으로 넘어감 (초)");
    MEALKIT_FIELD(f32, heartMid, 0.66f, "심장이 보통 박동으로 바뀌는 공포 반경 비율 (0~1, 이 안쪽)");
    MEALKIT_FIELD(f32, heartNear, 0.33f, "심장이 빠른 박동으로 바뀌는 공포 반경 비율 (0~1, 이 안쪽)");
    MEALKIT_FIELD(Vec3, heartBpm, (Vec3{60.0f, 90.0f, 130.0f}), "심장 박동 빠르기 (먼, 보통, 가까운 단계; 분당)");
    MEALKIT_FIELD(Vec3, heartScale, (Vec3{0.8f, 1.0f, 1.25f}), "심장 아이콘 크기 배율 (단계별)");
    MEALKIT_FIELD(Vec3, heartOpacity, (Vec3{0.45f, 0.7f, 1.0f}), "심장 아이콘 불투명도 (단계별)");
    MEALKIT_FIELD(f32, heartKick, 0.25f, "박동 순간 커지는 비율");
    // Role edge (3.5): a faint gradient at the screen's edges in the role's color instead of a banner
    MEALKIT_FIELD(f32, edgeRest, 0.35f, "평소 역할 가장자리 불투명도 (0~1)");
    MEALKIT_FIELD(f32, edgeFlash, 1.0f, "역할이 바뀐 순간 가장자리 불투명도");
    MEALKIT_FIELD(f32, edgeFlashSeconds, 1.2f, "번쩍임이 평소 값으로 돌아오는 시간 (초)");
    MEALKIT_FIELD(Color, liquidStart, (Color::rgb(78, 82, 52)), "가마솥 무대 물약 색 (시작: 탁한 흙탕물)");
    MEALKIT_FIELD(Color, liquidEnd, (Color::rgb(176, 84, 255)), "가마솥 무대 물약 색 (끝: 진한 보라)");
    MEALKIT_FIELD(f32, stageHintUntil, 0.06f, "개인 진행이 이보다 적으면 무대에 젓는 법을 보여 줌 (0~1)");
    MEALKIT_FIELD(f32, bubbleEvery, 35.0f, "가마솥 무대: 이만큼 저을 때마다 방울 하나 (도)");
    MEALKIT_FIELD(f32, bubbleLife, 0.9f, "가마솥 무대: 방울이 올라가 사라지기까지 (초)");
    MEALKIT_FIELD(f32, bubbleRise, 150.0f, "가마솥 무대: 방울이 올라가는 높이 (화면 단위)");
    MEALKIT_FIELD(f32, bubbleSize, 1.0f, "가마솥 무대: 방울 크기 배율 (진행할수록 조금 커짐)");
    MEALKIT_FIELD(f32, stageHintSpeed, 2.4f, "젓는 법 커서가 도는 빠르기 (rad/s)");
    MEALKIT_FIELD(f32, edgeFadeSeconds, 0.6f, "술래에서 생존자가 됐을 때 보라 가장자리가 사라지는 시간 (초)");
    MEALKIT_FIELD(f32, landDip, -0.12f, "착지 낙하 속도당 카메라 내려감 (m/s당 충격)");
    MEALKIT_FIELD(f32, dipFrequency, 3.0f, "카메라 내려감 스프링 진동수 (Hz)");
    MEALKIT_FIELD(f32, dipDamping, 0.55f, "카메라 내려감 스프링 감쇠");
    // A soft light that rides just above the camera, so the character you follow is lit from the front and not only by the moon
    MEALKIT_FIELD(Vec3, fillColor, (Vec3{1.0f, 0.86f, 0.7f}), "카메라 보조 조명 색 (선형, 세기 포함)");
    MEALKIT_FIELD(f32, fillRange, 7.0f, "카메라 보조 조명이 닿는 거리 (m, 0이면 끔)");
    MEALKIT_FIELD(f32, fillHeight, 0.4f, "카메라 보조 조명이 카메라보다 위에 있는 높이 (m)");
    // Minimap (assets/ui/hud.ui `minimap`, picture ui/minimap.png from art/ui/make_minimap.py): north up. The picture covers the whole map
    // (mapMinX..mapMaxX, mapMinZ..mapMaxZ) at mapPpm pixels per metre and scrolls under the frame so that I stay in the middle; hud.ui
    // gives the image its size in pixels (480 x 384 for 120 x 96 m at 4). One picture per level (docs/IMPROVEMENTS_2026-12-09c/08_MAP_UI.md):
    // the level comes from my feet's height against mapLevelSplit, held mapLevelHold past a split so a stair doesn't flicker
    MEALKIT_FIELD(f32, mapPpm, 4.0f, "미니맵 그림의 m당 화면 단위 (make_minimap.py PPM과 같게)");
    MEALKIT_FIELD(f32, mapMinX, -60.0f, "미니맵 그림 왼쪽 끝 (m; Moonmire 120 x 96 m, art/ui/make_minimap_moonmire.py)");
    MEALKIT_FIELD(f32, mapMaxZ, 48.0f, "미니맵 그림 위쪽 끝 (m)");
    MEALKIT_FIELD(f32, mapWidth, 120.0f, "지도 가로 (m)");
    MEALKIT_FIELD(f32, mapDepth, 96.0f, "지도 세로 (m)");
    MEALKIT_FIELD(Vec3, mapLevelSplit, (Vec3{-2.0f, 2.0f, 6.0f}), "층 경계 높이 (지하|지상, 지상|2층, 2층|3층; m)");
    MEALKIT_FIELD(f32, mapLevelHold, 0.6f, "층 경계를 이만큼 넘어야 층이 바뀜 (m)");
    MEALKIT_FIELD(f32, bigMapScale, 7.5f, "큰 지도의 m당 화면 단위 (900 x 720 = 120 x 96 m)");
    MEALKIT_FIELD(f32, mapPixels, 300.0f, "미니맵 그림 한 변 (화면 단위)");
    MEALKIT_FIELD(f32, mapMeSize, 28.0f, "미니맵 내 화살표 크기 (화면 단위, 다른 아이콘보다 크다)");
    MEALKIT_FIELD(f32, mapSurvivorSize, 16.0f, "미니맵 생존자 아이콘 크기");
    MEALKIT_FIELD(f32, mapTaggerSize, 22.0f, "미니맵 술래 아이콘 크기");
    MEALKIT_FIELD(f32, mapGateSize, 24.0f, "미니맵 출구 아이콘 크기");
    MEALKIT_FIELD(f32, mapCauldronSize, 24.0f, "미니맵 가마솥 아이콘 크기");
    MEALKIT_FIELD(Color, mapCauldronColor, (Color::rgb(255, 160, 60)), "미니맵 가마솥 색");
    MEALKIT_FIELD(f32, mapSight, 26.0f, "미니맵에 다른 사람이 보이는 거리 (m, 시야 안이고 벽에 안 가릴 때만)");
    MEALKIT_FIELD(f32, mapSightCos, 0.2f, "미니맵에 보이는 시야 범위 (바라보는 방향과의 cos, 0.2 = 좌우 약 78도)");
    MEALKIT_FIELD(f32, mapFadeSeconds, 0.5f, "시야에서 벗어난 사람이 미니맵에서 사라지는 시간 (초)");
    // Items
    // Rules v2: attacks, hits, downed survivors, taggers
    MEALKIT_FIELD(f32, attackKick, 5.0f, "공격할 때 늘어남 (충격)");
    MEALKIT_FIELD(f32, hitKick, -6.0f, "맞은 쪽 찌그러짐 (충격)");
    MEALKIT_FIELD(f32, hitSpin, 14.0f, "맞은 쪽 회전 (rad/s)");
    MEALKIT_FIELD(f32, downedHeight, 0.35f, "기절한 캐릭터 높이 배율 (엎드림)");
    MEALKIT_FIELD(f32, taggerScale, 1.15f, "술래 크기 배율");
    MEALKIT_FIELD(f32, taggerTint, 0.6f, "술래 색을 진홍으로 섞는 비율 (0~1)");
    MEALKIT_FIELD(Color, taggerColor, (Color::rgb(160, 90, 240)), "술래 색 (보라: 오라, 미니맵, 상단 바, UI 토큰 tagger와 같은 색)");
    MEALKIT_FIELD(f32, formTint, 0.2f, "텍스처가 있는 폼에 세트 색을 섞는 비율 (0~1, 0이면 텍스처 그대로)");
    MEALKIT_FIELD(f32, taggerFormTint, 0.15f, "텍스처가 있는 술래 폼에 진홍을 섞는 비율 (0~1)");
    MEALKIT_FIELD(f32, swapLightRange, 6.0f, "교체 불빛 범위 (m)");
    MEALKIT_FIELD(Vec3, swapLight, (Vec3{8.0f, 1.5f, 1.8f}), "교체 불빛 (선형 색 × 세기)");
    MEALKIT_FIELD(f32, swapLightSeconds, 0.35f, "교체 불빛 시간 (초)");
    MEALKIT_FIELD(f32, dangerVignette, 0.35f, "기절했을 때 비네트");
    // Cauldrons, exits, crows, statues (rules v3)
    MEALKIT_FIELD(Color, pillarColor, (Color::rgb(120, 255, 170)), "젓는 가마솥 빛기둥 색");
    MEALKIT_FIELD(Vec3, pillarSize, (Vec3{0.5f, 8.0f, 0.5f}), "빛기둥 크기 (m)");
    MEALKIT_FIELD(Color, lockedColor, (Color::rgb(200, 60, 40)), "걷어차인 가마솥 뚜껑 색");
    MEALKIT_FIELD(Color, doneColor, (Color::rgb(255, 220, 120)), "다 끓은 가마솥 빛기둥 색");
    MEALKIT_FIELD(Vec3, donePillarSize, (Vec3{0.8f, 14.0f, 0.8f}), "다 끓은 가마솥 빛기둥 크기 (m)");
    MEALKIT_FIELD(Color, gateColor, (Color::rgb(60, 58, 66)), "닫힌 출구 색 (모델이 없을 때)");
    MEALKIT_FIELD(Color, gatePoweredColor, (Color::rgb(120, 200, 255)), "마력이 들어온 출구 색 (모델이 없을 때)");
    MEALKIT_FIELD(Color, gateOpenColor, (Color::rgb(160, 230, 255)), "열린 출구 바닥 빛 색");
    MEALKIT_FIELD(Color, hatchColor, (Color::rgb(70, 62, 52)), "닫힌 비상 출구 뚜껑 색");
    MEALKIT_FIELD(Color, hatchOpenColor, (Color::rgb(140, 255, 200)), "열린 비상 출구 색");
    MEALKIT_FIELD(Color, crowColor, (Color::rgb(18, 18, 22)), "까마귀 색");
    MEALKIT_FIELD(f32, statueChoosingFlash, 0.6f, "조형물 고르는 동안 번쩍임");
    // Map objects (graybox look until M8)
    MEALKIT_FIELD(Color, windowColor, (Color::rgb(140, 106, 72)), "창틀 색");
    MEALKIT_FIELD(Color, barrierColor, (Color::rgb(190, 110, 255)), "세운 마법 장벽 색");
    MEALKIT_FIELD(Color, barrierRuneColor, (Color::rgb(120, 70, 170)), "세우기 전 장벽 바닥 무늬 색");
    MEALKIT_FIELD(f32, barrierGlow, 0.45f, "세운 장벽 빛 (0~1)");
    MEALKIT_FIELD(f32, barrierRiseTime, 0.7f, "장벽이 바닥에서 솟아오르는 시간 (초)");
    MEALKIT_FIELD(f32, barrierRiseFlash, 0.8f, "장벽이 솟을 때 더해지는 빛 (0~1, 다 솟으면 사라짐)");
    // Information, perks, abilities (graybox look until M7/M8)
    MEALKIT_FIELD(Color, footprintColor, (Color::rgb(255, 196, 96)), "발자국 색 (술래에게만)");
    MEALKIT_FIELD(f32, footprintSize, 0.62f, "룬 발자국 데칼 한 변 (m)");
    MEALKIT_FIELD(f32, footprintSide, 0.17f, "왼발·오른발이 가운데에서 벌어지는 거리 (m)");
    MEALKIT_FIELD(f32, footprintFadeFrom, 0.7f, "수명의 이만큼이 지나면 흐려지기 시작 (0~1)");
    MEALKIT_FIELD(f32, footprintProbe, 0.5f, "발자국 아래 표면을 찾는 광선 길이의 반 (m, 발 위아래로)");
    MEALKIT_FIELD(f32, footprintLift, 0.025f, "발자국이 찾은 표면보다 떠 있는 높이 (m)");
    MEALKIT_FIELD(Color, firewallColor, (Color::rgb(255, 120, 30)), "화염벽 색");
    MEALKIT_FIELD(Color, frostColor, (Color::rgb(150, 220, 255)), "서리 장판 색");
    MEALKIT_FIELD(Color, vineColor, (Color::rgb(80, 200, 70)), "덩굴 색");
    MEALKIT_FIELD(Color, sealColor, (Color::rgb(176, 104, 255)), "봉인된 창틀 룬 격자 색");
    MEALKIT_FIELD(Color, revealColor, (Color::rgb(255, 60, 40)), "끓어넘친 가마솥 표시 색 (술래에게만)");
    MEALKIT_FIELD(Vec3, beaconSize, (Vec3{0.2f, 12.0f, 0.2f}), "약초 감각 기둥 크기 (m)");
    MEALKIT_FIELD(Color, promptColor, (Color::rgb(255, 255, 255)), "상호작용 대상 표시 색 (바닥의 은은한 링)");
    MEALKIT_FIELD(f32, promptSize, 1.5f, "상호작용 대상 표시 크기 (m)");
    MEALKIT_FIELD(f32, promptGlow, 0.3f, "상호작용 대상 표시 밝기 (0~1)");
    MEALKIT_FIELD(f32, promptBlockedGlow, 0.1f, "할 수 없는 대상 표시 밝기 (0~1)");
    // Effects of docs/IMPROVEMENTS_2026-12-09.md 2 and 6 (aura, boost dust, stars, vulnerable cracks): all view only
    MEALKIT_FIELD(Color, auraColor, (Color::rgb(176, 104, 255)), "술래 보라 오라 색");
    MEALKIT_FIELD(f32, auraRadius, 1.2f, "술래 발밑 원 반지름 (m)");
    MEALKIT_FIELD(u32, auraParticles, 18, "술래 몸 주위 피어오르는 입자 수");
    MEALKIT_FIELD(f32, auraPulseScale, 0.5f, "새 술래가 붙잡힌 채 있는 동안 오라가 커지는 정도 (배율 − 1)");
    MEALKIT_FIELD(f32, auraSeeRange, 40.0f, "다른 술래의 오라가 보이는 거리 (m, 벽 뒤는 안 보임)");
    MEALKIT_FIELD(Color, hitBoostColor, (Color::rgb(255, 150, 60)), "맞은 뒤 가속의 먼지·잔불 색");
    MEALKIT_FIELD(Color, perkBoostColor, (Color::rgb(120, 220, 255)), "퍽 가속의 먼지 색");
    MEALKIT_FIELD(Color, swapBoostColor, (Color::rgb(176, 104, 255)), "교체 직후 가속의 먼지 색");
    MEALKIT_FIELD(f32, boostPuffEvery, 0.08f, "가속 먼지 뭉치가 나오는 간격 (초)");
    MEALKIT_FIELD(Color, starColor, (Color::rgb(255, 224, 110)), "기절·스턴 별 색");
    MEALKIT_FIELD(f32, starSize, 0.26f, "별 크기 (m)");
    MEALKIT_FIELD(f32, starRadius, 0.38f, "별이 머리 위에서 도는 반지름 (m)");
    MEALKIT_FIELD(f32, starHeight, 1.15f, "별이 도는 높이 (m, 캐릭터 중심에서)");
    MEALKIT_FIELD(Color, crackColor, (Color::rgb(255, 120, 190)), "취약 상태 균열 빛 색");
    MEALKIT_FIELD(f32, transformSeconds, 0.6f, "역할이 바뀔 때 변신 연기가 도는 시간 (초)");
    MEALKIT_FIELD(Color, transformColor, (Color::rgb(150, 120, 190)), "변신 연기 색");
    MEALKIT_FIELD(Color, steamColor, (Color::rgb(220, 230, 255)), "취약 상태 김 색");
};

} // namespace fusetag
