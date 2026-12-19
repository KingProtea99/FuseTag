#pragma once

#include "sim/World.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/scene/Scene.h"
#include "view/tuning/CameraTuning.h"
#include "view/tuning/FigureTuning.h"
#include "view/tuning/JuiceTuning.h"

#include <array>


// View tuning: assets/view.tuning (edited in the "View" tab of the editor [Tuning] panel). Holds display-only values (camera, colors).
// Not in the content hash, so it changes immediately even during multiplayer play. The view side reads it with ctx.viewTuning<ViewTuning>().
// Can't be read from sim/ (SimCheck blocks view/ headers). Game rule values are in sim/Tuning.h.
// The camera, juice and figure structs are in view/tuning/ so a file that needs only one of them doesn't recompile when another changes.
namespace fusetag {

using mealkit::Color;

MEALKIT_STRUCT(ViewTuning) {
    MEALKIT_FIELD(CameraTuning, camera, {}, "카메라");
    MEALKIT_FIELD(Vec3, pawnSize, (Vec3{0.8f, 1.8f, 0.8f}), "캐릭터 크기 (m, 모델이 없을 때 상자로 그린다)");
    MEALKIT_FIELD(std::string, windowModel, "models/props/window.glb", "창틀(문턱) 모델 (1 m 상자; 비우면 상자)");
    MEALKIT_FIELD(f32, sillProud, 0.08f, "창틀·장벽이 벽 두께보다 더 튀어나오는 길이 (m, 벽과 같은 면에서 z파이팅 나는 것을 막음)");
    MEALKIT_FIELD(std::string, gateModel, "", "닫힌 출구 모델 (얇은 축이 Z인 1 m 상자; 비우면 상자)");
    MEALKIT_FIELD(std::string, barrierModel, "models/props/barrier.glb", "세운 마법 장벽 모델 (얇은 축이 Z인 1 m 상자; 비우면 상자)");
    MEALKIT_FIELD(std::string, barrierDownModel, "models/props/barrier_scroll.glb", "세우기 전 장벽 모델 (바닥의 두루마리, 은은히 맥동; 비우면 바닥 룬 상자)");
    MEALKIT_FIELD(f32, barrierDownHeight, 0.35f, "세우기 전 두루마리 높이 (m)");
    MEALKIT_FIELD(std::string, pawnModel, "models/characters/Knight.glb", "기본 캐릭터 모델 (스킨, 세트가 모델을 정하지 않을 때; 비우면 상자)");
    MEALKIT_FIELD(std::string, animSet, "kaykit", "모든 폼의 애니메이션 세트 (assets/animation/<이름>.anim)");
    MEALKIT_FIELD(f32, footOffset, 1.0f, "캐릭터 중심에서 발까지 (m, 반 높이 0.9 + 떠 있는 높이 move.floatHeight 0.1)");
    MEALKIT_FIELD(f32, turnSpeed, 14.0f, "이동 방향으로 도는 빠르기 (1/s)");
    MEALKIT_FIELD(FigureTuning, figure, {}, "캡슐 캐릭터 (몸·머리·떠 있는 손발)");
    MEALKIT_FIELD(JuiceTuning, juice, {}, "손맛 (스쿼시, 빛, 화면 효과)");
    MEALKIT_FIELD(f32, resultsSeconds, 20.0f, "결과 화면 뒤 방장이 자동으로 로비로 돌아가기까지 (초)");
    MEALKIT_FIELD(f32, chatShowSeconds, 8.0f, "매치 중 새 채팅 줄을 보여 주는 시간 (초)");
};

} // namespace fusetag
