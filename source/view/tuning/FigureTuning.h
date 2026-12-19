#pragma once

#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

#include <string>

namespace fusetag {

using mealkit::f32;
using mealkit::Vec3;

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

} // namespace fusetag
