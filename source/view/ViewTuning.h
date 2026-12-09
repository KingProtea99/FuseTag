#pragma once

#include "sim/World.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/scene/Scene.h"

#include <array>

// View tuning: assets/view.tuning (edited in the "View" tab of the editor [Tuning] panel). Holds display-only values (camera, colors).
// Not in the content hash, so it changes immediately even during multiplayer play. The view side reads it with ctx.viewTuning<ViewTuning>().
// Can't be read from sim/ (SimCheck blocks view/ headers). Game rule values are in sim/Tuning.h.
namespace fusetag {

using mealkit::Color;

// Third-person camera when the scene has no active virtual camera (scene virtual_camera objects override it)
inline mealkit::scene::VirtualCameraFields defaultFollowCamera() {
    mealkit::scene::VirtualCameraFields f;
    // Over-the-shoulder, close (docs/DBD_OVERHAUL.md 6.1). The wheel zoom is off (zoomStep 0) and the range is narrow.
    f.height = 0.95f; // lowered from 1.55 (2026-12-09, again 1.25 -> 0.95): the eye sits at the character's head, not above it
    f.distance = 2.5f;
    f.minDistance = 2.1f;
    f.maxDistance = 3.4f;
    f.yaw = 45.0f;
    f.pitch = 0.0f;
    f.minPitch = -40.0f;
    f.maxPitch = 60.0f;
    f.damping = 0.05f;
    f.collisionRadius = 0.25f;
    return f;
}

// The tagger's camera (a taller body: higher and a little farther). The camera blends between the two profiles when the role changes
inline mealkit::scene::VirtualCameraFields defaultTaggerCamera() {
    mealkit::scene::VirtualCameraFields f = defaultFollowCamera();
    f.height = 1.35f;
    f.distance = 3.1f;
    f.minDistance = 2.7f;
    f.maxDistance = 4.0f;
    return f;
}

// Camera behind the menu/lobby: slowly circles the scene center
inline mealkit::scene::VirtualCameraFields defaultMenuCamera() {
    mealkit::scene::VirtualCameraFields f;
    f.body = mealkit::scene::CameraBody::Orbit;
    f.distance = 20.0f;
    f.yaw = 45.0f;
    f.pitch = 30.0f;
    f.orbitSpeed = 4.0f;
    return f;
}

MEALKIT_STRUCT(CameraTuning) {
    MEALKIT_FIELD(f32, orbitSensitivity, 0.005f, "회전 감도 (rad/픽셀)");
    MEALKIT_FIELD(f32, zoomStep, 0.0f, "휠 한 칸 줌 (m, 0 = 줌 끔)");
    MEALKIT_FIELD(f32, nearPlane, 0.1f, "가까운 자르기 면 (m)");
    MEALKIT_FIELD(f32, farPlane, 1000.0f, "먼 자르기 면 (m)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, fallback, defaultFollowCamera(), "기본 카메라 (씬에 가상 카메라가 없을 때)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, tagger, defaultTaggerCamera(), "술래 카메라 (역할이 바뀌면 blendSeconds 동안 섞인다)");
    MEALKIT_FIELD(f32, shoulderOffset, 0.45f, "어깨 너머 오프셋 (m, 캐릭터가 화면 왼쪽으로: 따라가는 점을 카메라 오른쪽으로 옮긴다)");
    MEALKIT_FIELD(f32, profileBlend, 0.4f, "생존자 ↔ 술래 카메라가 섞이는 시간 (초)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, menu, defaultMenuCamera(), "메뉴 뒤 카메라");
    // Inside a cabinet (docs/IMPROVEMENTS_2026-12-09b.md 1.3): a first person look out of the door, turning only a little
    MEALKIT_FIELD(f32, cabinetEye, 1.45f, "캐비닛 안 눈높이 (m, 캐비닛 바닥에서)");
    MEALKIT_FIELD(f32, cabinetOut, 0.06f, "눈이 문 면보다 앞에 있는 거리 (m, 문 모델에 가리지 않게)");
    MEALKIT_FIELD(f32, cabinetYaw, 35.0f, "캐비닛 안에서 좌우로 둘러보는 한계 (도)");
    MEALKIT_FIELD(f32, cabinetPitch, 15.0f, "캐비닛 안에서 위아래로 둘러보는 한계 (도)");
    MEALKIT_FIELD(f32, cabinetBlend, 0.25f, "3인칭 ↔ 캐비닛 시점이 섞이는 시간 (초)");
    MEALKIT_FIELD(f32, topHeight, 7.0f, "젓는 동안 가마솥 위 탑뷰 카메라 높이 (m, 다가오는 술래가 보이게)");
    MEALKIT_FIELD(f32, topBack, 2.5f, "탑뷰 카메라가 원래 보던 방향 뒤로 물러난 거리 (m)");
    MEALKIT_FIELD(f32, topBlend, 0.4f, "탑뷰로 바뀌는 시간 (초)");
};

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
    // gives the image its size in pixels (384 x 320 for 96 x 80 m at 4). One picture per level (docs/IMPROVEMENTS_2026-12-09c/08_MAP_UI.md):
    // the level comes from my feet's height against mapLevelSplit, held mapLevelHold past a split so a stair doesn't flicker
    MEALKIT_FIELD(f32, mapPpm, 4.0f, "미니맵 그림의 m당 화면 단위 (make_minimap.py PPM과 같게)");
    MEALKIT_FIELD(f32, mapMinX, -48.0f, "미니맵 그림 왼쪽 끝 (m)");
    MEALKIT_FIELD(f32, mapMaxZ, 40.0f, "미니맵 그림 위쪽 끝 (m)");
    MEALKIT_FIELD(f32, mapWidth, 96.0f, "지도 가로 (m)");
    MEALKIT_FIELD(f32, mapDepth, 80.0f, "지도 세로 (m)");
    MEALKIT_FIELD(Vec3, mapLevelSplit, (Vec3{-2.0f, 2.0f, 6.0f}), "층 경계 높이 (지하|지상, 지상|2층, 2층|3층; m)");
    MEALKIT_FIELD(f32, mapLevelHold, 0.6f, "층 경계를 이만큼 넘어야 층이 바뀜 (m)");
    MEALKIT_FIELD(f32, bigMapScale, 9.0f, "큰 지도의 m당 화면 단위 (864 x 720)");
    MEALKIT_FIELD(f32, mapPixels, 300.0f, "미니맵 그림 한 변 (화면 단위)");
    MEALKIT_FIELD(f32, mapMeSize, 28.0f, "미니맵 내 화살표 크기 (화면 단위, 다른 아이콘보다 크다)");
    MEALKIT_FIELD(f32, mapSurvivorSize, 16.0f, "미니맵 생존자 아이콘 크기");
    MEALKIT_FIELD(f32, mapTaggerSize, 22.0f, "미니맵 술래 아이콘 크기");
    MEALKIT_FIELD(f32, mapHerbSize, 18.0f, "미니맵 약초 아이콘 크기 (필요한 것)");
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
    // Herbs, cauldrons, statues (graybox look until M8)
    MEALKIT_FIELD(Vec3, sourceSize, (Vec3{0.9f, 0.4f, 0.9f}), "약초 수급처 받침 크기 (m)");
    MEALKIT_FIELD(f32, stockSize, 0.25f, "재고 한 개 크기 (m)");
    MEALKIT_FIELD(f32, droppedSize, 0.3f, "떨어진 약초 크기 (m)");
    MEALKIT_FIELD(f32, droppedBob, 0.12f, "떨어진 약초 오르내림 (m)");
    MEALKIT_FIELD(Color, pillarColor, (Color::rgb(120, 255, 170)), "젓는 가마솥 빛기둥 색");
    MEALKIT_FIELD(Vec3, pillarSize, (Vec3{0.5f, 8.0f, 0.5f}), "빛기둥 크기 (m)");
    MEALKIT_FIELD(Color, lockedColor, (Color::rgb(200, 60, 40)), "걷어차인 가마솥 뚜껑 색");
    MEALKIT_FIELD(f32, statueChoosingFlash, 0.6f, "조형물 고르는 동안 번쩍임");
    // Map objects (graybox look until M8)
    MEALKIT_FIELD(Color, windowColor, (Color::rgb(140, 106, 72)), "창틀 색");
    MEALKIT_FIELD(Color, cabinetColor, (Color::rgb(110, 90, 70)), "캐비닛 색");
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


// Herb missions (view/HerbMission.cpp, docs/IMPROVEMENTS_2026-12-09b.md 4.1): the minigames play on the local screen only, so their
// numbers are view values; the simulation checks herbMissionMin itself
MEALKIT_STRUCT(MissionTuning) {
    MEALKIT_FIELD(f32, ghostIdle, 5.0f, "아무 입력 없이 이만큼 지나면 시범 커서가 다시 나옴 (초)");
    MEALKIT_FIELD(f32, ghostLoop, 1.6f, "시범 커서 동작 한 번 (초)");
    MEALKIT_FIELD(f32, cursorSpeed, 1.0f, "미션 커서: 마우스 픽셀당 움직임 (보드 단위)");
    MEALKIT_FIELD(f32, resultSeconds, 0.6f, "성공·실패를 보여준 뒤 창을 닫기까지 (초)");
    // Moonpetal: keep the moonbeam on the flower
    MEALKIT_FIELD(f32, moonHold, 2.4f, "달꽃잎: 달빛을 꽃에 맞춘 채 있어야 하는 시간 (초)");
    MEALKIT_FIELD(f32, moonReach, 34.0f, "달꽃잎: 맞았다고 보는 거리 (보드 단위)");
    MEALKIT_FIELD(f32, moonDrift, 70.0f, "달꽃잎: 꽃이 흔들리는 폭 (보드 단위)");
    MEALKIT_FIELD(f32, moonDriftSpeed, 1.3f, "달꽃잎: 꽃이 흔들리는 빠르기 (rad/초)");
    // Embermoss: blow on the ember, keep the heat in the green band
    MEALKIT_FIELD(f32, emberPuff, 0.12f, "불씨이끼: 클릭 한 번에 오르는 열기 (0~1)");
    MEALKIT_FIELD(f32, emberCool, 0.22f, "불씨이끼: 초당 식는 열기");
    MEALKIT_FIELD(f32, emberLow, 0.55f, "불씨이끼: 초록 구간 아래 끝");
    MEALKIT_FIELD(f32, emberHigh, 0.78f, "불씨이끼: 초록 구간 위 끝 (1에 닿으면 탐 = 실패)");
    MEALKIT_FIELD(f32, emberHold, 3.8f, "불씨이끼: 초록 구간에 모아야 하는 시간 (초)");
    // Frostroot: cracks light up in order, click them back in that order
    MEALKIT_FIELD(u32, frostCracks, 6, "서리뿌리: 금 수 (최대 6)");
    MEALKIT_FIELD(f32, frostShow, 0.45f, "서리뿌리: 금 하나가 빛나는 시간 (초)");
    MEALKIT_FIELD(f32, frostReach, 36.0f, "서리뿌리: 클릭이 금에 맞았다고 보는 거리 (보드 단위)");
    MEALKIT_FIELD(u32, frostMistakes, 3, "서리뿌리: 이만큼 틀리면 실패");
    // Starcap: drag through the stars in number order (holding the button)
    MEALKIT_FIELD(u32, stars, 6, "별버섯: 별 수 (최대 6)");
    MEALKIT_FIELD(f32, starReach, 30.0f, "별버섯: 별을 지났다고 보는 거리 (보드 단위)");
    // Mandrake: pull down slowly; pulling while it shivers fills the scream gauge
    MEALKIT_FIELD(f32, mandrakePull, 1600.0f, "만드라고라: 다 뽑는 데 필요한 당김 (마우스 픽셀)");
    MEALKIT_FIELD(f32, mandrakeScream, 0.004f, "만드라고라: 떨 때 당긴 픽셀당 비명 게이지");
    MEALKIT_FIELD(f32, mandrakeCalm, 0.25f, "만드라고라: 초당 줄어드는 비명 게이지");
    MEALKIT_FIELD(f32, mandrakeShiverMin, 0.6f, "만드라고라: 떨기 사이 최소 (초)");
    MEALKIT_FIELD(f32, mandrakeShiverMax, 1.6f, "만드라고라: 떨기 사이 최대 (초)");
    MEALKIT_FIELD(f32, mandrakeShiver, 0.7f, "만드라고라: 한 번 떠는 시간 (초)");
    // Wispbloom: click when a wisp crosses the bottle's mouth
    MEALKIT_FIELD(u32, wisps, 3, "도깨비꽃: 잡을 도깨비불 수 (최대 4)");
    MEALKIT_FIELD(f32, wispSpeed, 1.8f, "도깨비꽃: 도깨비불이 오가는 빠르기 (rad/초)");
    MEALKIT_FIELD(f32, wispMouth, 34.0f, "도깨비꽃: 병 입구 폭의 반 (보드 단위)");
};

// The floating capsule character (docs/IMPROVEMENTS_2026-12-09c/03_CHARACTER.md 1): separate parts (art/blender/make_capsule_character.py),
// placed every frame by view/Draw.cpp. Lengths in m about the point on the ground under the character, +z forward
MEALKIT_STRUCT(FigureTuning) {
    MEALKIT_FIELD(std::string, body, "models/characters/capsule/body.glb", "몸 (캡슐, 세트 색으로 물듦; 비우면 예전 스킨 모델)");
    MEALKIT_FIELD(std::string, head, "models/characters/capsule/head.glb", "머리");
    MEALKIT_FIELD(std::string, hand, "models/characters/capsule/hand.glb", "손");
    MEALKIT_FIELD(std::string, foot, "models/characters/capsule/foot.glb", "발");
    MEALKIT_FIELD(f32, bodyHeight, 0.95f, "몸 캡슐 높이 (모델과 같게)");
    MEALKIT_FIELD(f32, bodyRadius, 0.36f, "몸 캡슐 반지름 (모델과 같게, 누웠을 때 높이)");
    MEALKIT_FIELD(f32, hover, 0.27f, "몸 아래가 땅에서 떠 있는 높이 (발이 그 사이에 뜬다)");
    MEALKIT_FIELD(f32, headGap, 0.25f, "몸 위 끝에서 머리 중심까지");
    MEALKIT_FIELD(f32, stride, 1.2f, "한 걸음 주기 (m: 이만큼 가면 두 발이 한 번씩 딛는다)");
    MEALKIT_FIELD(f32, stepLength, 0.34f, "발이 앞뒤로 오가는 거리 (반쪽)");
    MEALKIT_FIELD(f32, footLift, 0.13f, "발이 드는 높이");
    MEALKIT_FIELD(f32, footSide, 0.17f, "발 좌우 간격 (반쪽, 발자국 footprintSide와 같게)");
    MEALKIT_FIELD(f32, footHeight, 0.07f, "딛은 발 중심 높이");
    MEALKIT_FIELD(f32, handSide, 0.5f, "손 좌우 거리");
    MEALKIT_FIELD(f32, handHeight, 0.62f, "손 높이");
    MEALKIT_FIELD(f32, handSwing, 0.22f, "걸을 때 손이 앞뒤로 흔들리는 거리");
    MEALKIT_FIELD(f32, bob, 0.045f, "걸을 때 몸이 오르내리는 높이");
    MEALKIT_FIELD(f32, breathe, 0.018f, "서 있을 때 숨쉬기 높이");
    MEALKIT_FIELD(f32, lean, 0.16f, "전력으로 달릴 때 앞으로 기울기 (rad)");
    MEALKIT_FIELD(f32, runSpeed, 4.5f, "이 속도에서 걸음 폭과 기울기가 다 찬다 (m/s)");
    MEALKIT_FIELD(f32, limbFollow, 30.0f, "손발이 자리를 따라가는 빠르기 (1/s, 낮을수록 둥둥 늦게 따라온다)");
    MEALKIT_FIELD(f32, limbFollowLimp, 7.0f, "쓰러질 때 손발이 따라가는 빠르기 (1/s, 흐느적)");
    MEALKIT_FIELD(f32, headYawMax, 70.0f, "고개가 몸에서 돌 수 있는 각 (도, 넘으면 몸이 천천히 따라 돈다)");
    MEALKIT_FIELD(f32, headTurn, 10.0f, "고개가 보는 쪽으로 도는 빠르기 (1/s)");
    MEALKIT_FIELD(f32, bodyFollow, 3.0f, "서 있을 때 고개 한계를 넘으면 몸이 따라 도는 빠르기 (1/s)");
    MEALKIT_FIELD(f32, fallTime, 0.4f, "기절해서 앞으로 쓰러지는 시간 (초)");
    MEALKIT_FIELD(f32, fallBounce, 0.14f, "쓰러진 뒤 튀어 오르는 각 (rad)");
    MEALKIT_FIELD(f32, riseTime, 0.5f, "일어나는 시간 (초)");
    MEALKIT_FIELD(f32, crawlReach, 0.3f, "기어갈 때 손이 앞으로 뻗는 거리");
    MEALKIT_FIELD(f32, propTint, 0.15f, "세트 소품에 술래 보라가 섞이는 정도");
    MEALKIT_FIELD(f32, ragdollBodyOffset, -0.08f, "래그돌일 때 몸 캡슐이 골반에서 위아래로 떨어진 거리 (래그돌 키의 비율, - = 다리 쪽)");
    MEALKIT_FIELD(f32, diveLean, 1.0f, "데드하드: 몸을 날릴 때 앞으로 기우는 각 (rad)");
};

MEALKIT_STRUCT(ViewTuning) {
    MEALKIT_FIELD(CameraTuning, camera, {}, "카메라");
    MEALKIT_FIELD(Vec3, pawnSize, (Vec3{0.8f, 1.8f, 0.8f}), "캐릭터 크기 (m, 모델이 없을 때 상자로 그린다)");
    MEALKIT_FIELD(std::string, windowModel, "models/props/window.glb", "창틀(문턱) 모델 (1 m 상자; 비우면 상자)");
    MEALKIT_FIELD(f32, sillProud, 0.08f, "창틀·장벽이 벽 두께보다 더 튀어나오는 길이 (m, 벽과 같은 면에서 z파이팅 나는 것을 막음)");
    MEALKIT_FIELD(std::string, cabinetModel, "models/props/cabinet.glb", "캐비닛 모델 (문이 -Z를 보는 1 m 상자; 비우면 상자)");
    MEALKIT_FIELD(std::string, barrierModel, "models/props/barrier.glb", "세운 마법 장벽 모델 (얇은 축이 Z인 1 m 상자; 비우면 상자)");
    MEALKIT_FIELD(std::string, barrierDownModel, "models/props/barrier_scroll.glb", "세우기 전 장벽 모델 (바닥의 두루마리, 은은히 맥동; 비우면 바닥 룬 상자)");
    MEALKIT_FIELD(f32, barrierDownHeight, 0.35f, "세우기 전 두루마리 높이 (m)");
    MEALKIT_FIELD(std::string, herbSourceModel, "models/props/herb_source.glb", "약초 수급처 받침 모델 (비우면 상자)");
    MEALKIT_FIELD(std::string, herbModelPrefix, "models/props/herb_", "약초 모델 경로 앞부분: 뒤에 약초 id와 .glb (없으면 상자)");
    MEALKIT_FIELD(f32, herbModelScale, 1.6f, "재고·떨어진 약초 모델 크기 배율 (stockSize, droppedSize에 곱함)");
    MEALKIT_FIELD(std::string, pawnModel, "models/characters/Knight.glb", "기본 캐릭터 모델 (스킨, 세트가 모델을 정하지 않을 때; 비우면 상자)");
    MEALKIT_FIELD(std::string, animSet, "kaykit", "모든 폼의 애니메이션 세트 (assets/animation/<이름>.anim)");
    MEALKIT_FIELD(f32, footOffset, 1.0f, "캐릭터 중심에서 발까지 (m, 반 높이 0.9 + 떠 있는 높이 move.floatHeight 0.1)");
    MEALKIT_FIELD(f32, turnSpeed, 14.0f, "이동 방향으로 도는 빠르기 (1/s)");
    MEALKIT_FIELD(FigureTuning, figure, {}, "캡슐 캐릭터 (몸·머리·떠 있는 손발)");
    MEALKIT_FIELD(JuiceTuning, juice, {}, "손맛 (스쿼시, 빛, 화면 효과)");
    MEALKIT_FIELD(MissionTuning, mission, {}, "약초 미션 (미니게임)");
    MEALKIT_FIELD(f32, resultsSeconds, 20.0f, "결과 화면 뒤 방장이 자동으로 로비로 돌아가기까지 (초)");
    MEALKIT_FIELD(f32, chatShowSeconds, 8.0f, "매치 중 새 채팅 줄을 보여 주는 시간 (초)");
};

} // namespace fusetag
