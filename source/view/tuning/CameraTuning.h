#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"
#include "mealkit/scene/Scene.h"

namespace fusetag {

using mealkit::f32;

// Third-person camera when the scene has no active virtual camera (scene virtual_camera objects override it)
inline mealkit::scene::VirtualCameraFields defaultFollowCamera() {
    mealkit::scene::VirtualCameraFields f;
    // Over-the-shoulder, close (docs/DBD_OVERHAUL.md 6.1). The wheel zoom is off (zoomStep 0) and the range is narrow.
    f.height = 1.4f; // 2026-12-14: farther and higher (was 0.95 / 2.5 m): the character filled the screen and hid what was ahead
    f.distance = 3.8f;
    f.minDistance = 3.0f;
    f.maxDistance = 5.0f;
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
    f.height = 1.7f;
    f.distance = 4.3f;
    f.minDistance = 3.5f;
    f.maxDistance = 5.5f;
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
    MEALKIT_FIELD(f32, armRecover, 0.3f, "벽에서 벗어난 뒤 카메라 거리·어깨 오프셋이 돌아오는 시간 (초, 다가갈 때는 즉시)");
    MEALKIT_FIELD(f32, profileBlend, 0.4f, "생존자 ↔ 술래 카메라가 섞이는 시간 (초)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, menu, defaultMenuCamera(), "메뉴 뒤 카메라");
    MEALKIT_FIELD(f32, topHeight, 7.0f, "젓는 동안 가마솥 위 탑뷰 카메라 높이 (m, 다가오는 술래가 보이게)");
    MEALKIT_FIELD(f32, topBack, 2.5f, "탑뷰 카메라가 원래 보던 방향 뒤로 물러난 거리 (m)");
    MEALKIT_FIELD(f32, topBlend, 0.4f, "탑뷰로 바뀌는 시간 (초)");
};

} // namespace fusetag
