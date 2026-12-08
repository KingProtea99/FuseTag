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
    f.height = 1.55f;
    f.distance = 3.2f;
    f.minDistance = 2.6f;
    f.maxDistance = 4.0f;
    f.yaw = 45.0f;
    f.pitch = 10.0f;
    f.minPitch = -40.0f;
    f.maxPitch = 60.0f;
    f.damping = 0.05f;
    f.collisionRadius = 0.25f;
    return f;
}

// The tagger's camera (a taller body: higher and a little farther). The camera blends between the two profiles when the role changes
inline mealkit::scene::VirtualCameraFields defaultTaggerCamera() {
    mealkit::scene::VirtualCameraFields f = defaultFollowCamera();
    f.height = 2.0f;
    f.distance = 3.6f;
    f.minDistance = 3.0f;
    f.maxDistance = 4.4f;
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
    MEALKIT_FIELD(f32, fovSpeed, 6.0f, "최고 속도에서 넓어지는 시야각 (도)");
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
    // Hunter direction (an arrow on the ground around me) and camera
    MEALKIT_FIELD(f32, arrowRange, 12.0f, "술래 방향 화살표가 보이는 거리 (m)");
    MEALKIT_FIELD(f32, arrowDistance, 1.2f, "화살표가 놓이는 거리 (m, 내 중심에서)");
    MEALKIT_FIELD(Vec3, arrowSize, (Vec3{0.3f, 0.06f, 1.1f}), "화살표 크기 (m)");
    MEALKIT_FIELD(f32, landDip, -0.12f, "착지 낙하 속도당 카메라 내려감 (m/s당 충격)");
    MEALKIT_FIELD(f32, dipFrequency, 3.0f, "카메라 내려감 스프링 진동수 (Hz)");
    MEALKIT_FIELD(f32, dipDamping, 0.55f, "카메라 내려감 스프링 감쇠");
    // Items
    // Rules v2: attacks, hits, downed survivors, taggers
    MEALKIT_FIELD(f32, attackKick, 5.0f, "공격할 때 늘어남 (충격)");
    MEALKIT_FIELD(f32, hitKick, -6.0f, "맞은 쪽 찌그러짐 (충격)");
    MEALKIT_FIELD(f32, hitSpin, 14.0f, "맞은 쪽 회전 (rad/s)");
    MEALKIT_FIELD(f32, downedHeight, 0.35f, "기절한 캐릭터 높이 배율 (엎드림)");
    MEALKIT_FIELD(f32, taggerScale, 1.15f, "술래 크기 배율");
    MEALKIT_FIELD(f32, taggerTint, 0.6f, "술래 색을 진홍으로 섞는 비율 (0~1)");
    MEALKIT_FIELD(Color, taggerColor, (Color::rgb(200, 30, 45)), "술래 색 (진홍)");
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
    // Information, perks, abilities (graybox look until M7/M8)
    MEALKIT_FIELD(Color, footprintColor, (Color::rgb(255, 80, 60)), "발자국 색 (술래에게만)");
    MEALKIT_FIELD(Vec3, footprintSize, (Vec3{0.25f, 0.03f, 0.35f}), "발자국 크기 (m)");
    MEALKIT_FIELD(Color, firewallColor, (Color::rgb(255, 120, 30)), "화염벽 색");
    MEALKIT_FIELD(Color, frostColor, (Color::rgb(150, 220, 255)), "서리 장판 색");
    MEALKIT_FIELD(Color, vineColor, (Color::rgb(80, 200, 70)), "덩굴 색");
    MEALKIT_FIELD(Color, sealColor, (Color::rgb(220, 40, 40)), "봉인된 창틀 표시 색");
    MEALKIT_FIELD(Color, revealColor, (Color::rgb(255, 60, 40)), "끓어넘친 가마솥 표시 색 (술래에게만)");
    MEALKIT_FIELD(Vec3, beaconSize, (Vec3{0.2f, 12.0f, 0.2f}), "약초 감각 기둥 크기 (m)");
    MEALKIT_FIELD(Color, promptColor, (Color::rgb(255, 255, 255)), "상호작용 대상 표시 색 (바닥의 은은한 링)");
    MEALKIT_FIELD(f32, promptSize, 1.5f, "상호작용 대상 표시 크기 (m)");
    MEALKIT_FIELD(f32, promptGlow, 0.3f, "상호작용 대상 표시 밝기 (0~1)");
    MEALKIT_FIELD(f32, promptBlockedGlow, 0.1f, "할 수 없는 대상 표시 밝기 (0~1)");
};

using PlayerColors = std::array<Color, mealkit::session::kMaxPlayers>;

MEALKIT_STRUCT(ViewTuning) {
    MEALKIT_FIELD(CameraTuning, camera, {}, "카메라");
    MEALKIT_FIELD(Vec3, pawnSize, (Vec3{0.8f, 1.8f, 0.8f}), "캐릭터 크기 (m, 모델이 없을 때 상자로 그린다)");
    MEALKIT_FIELD(std::string, pawnModel, "models/characters/Knight.glb", "기본 캐릭터 모델 (스킨, 세트가 모델을 정하지 않을 때; 비우면 상자)");
    MEALKIT_FIELD(std::string, animSet, "kaykit", "모든 폼의 애니메이션 세트 (assets/animation/<이름>.anim)");
    MEALKIT_FIELD(f32, footOffset, 0.9f, "캐릭터 중심에서 발까지 (m)");
    MEALKIT_FIELD(f32, turnSpeed, 14.0f, "이동 방향으로 도는 빠르기 (1/s)");
    MEALKIT_FIELD(PlayerColors, playerColors,
                  (PlayerColors{Color::rgb(66, 135, 245), Color::rgb(235, 64, 52), Color::rgb(52, 199, 89),
                                Color::rgb(250, 204, 21), Color::rgb(168, 85, 247), Color::rgb(236, 72, 153),
                                Color::rgb(20, 184, 166), Color::rgb(249, 115, 22)}),
                  "플레이어 색");
    MEALKIT_FIELD(JuiceTuning, juice, {}, "손맛 (스쿼시, 빛, 화면 효과)");
    MEALKIT_FIELD(f32, bannerSeconds, 2.5f, "역할 배너가 보이는 시간 (초, 매치 시작과 역할 교체 때)");
    MEALKIT_FIELD(f32, feedSeconds, 4.0f, "이벤트 피드 한 줄이 보이는 시간 (초)");
    MEALKIT_FIELD(f32, resultsSeconds, 20.0f, "결과 화면 뒤 방장이 자동으로 로비로 돌아가기까지 (초)");
    MEALKIT_FIELD(f32, chatShowSeconds, 8.0f, "매치 중 새 채팅 줄을 보여 주는 시간 (초)");
};

} // namespace fusetag
