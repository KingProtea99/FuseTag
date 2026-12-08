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

MEALKIT_STRUCT(ChatLineVm) {
    MEALKIT_FIELD(std::string, name, {}, "보낸 사람");
    MEALKIT_FIELD(std::string, text, {}, "내용");
};

// One player in the status list (survivors, then the escaped, then taggers under their own header; docs/ART_DIRECTION.md 5 RosterRow)
MEALKIT_STRUCT(PlayerRowVm) {
    MEALKIT_FIELD(std::string, name, {}, "이름");
    MEALKIT_FIELD(mealkit::Color, color, {}, "플레이어 색");
    MEALKIT_FIELD(mealkit::Color, setColor, {}, "세트 주색");
    MEALKIT_FIELD(bool, firstTagger, false, "술래 칸의 첫 줄 (위에 술래 머리글)");
    MEALKIT_FIELD(bool, healthy, false, "건강한 생존자");
    MEALKIT_FIELD(bool, tagger, false, "술래");
    MEALKIT_FIELD(bool, vulnerable, false, "취약");
    MEALKIT_FIELD(bool, downed, false, "기절");
    MEALKIT_FIELD(bool, escaped, false, "탈출");
    MEALKIT_FIELD(bool, you, false, "나");
};

// One of my survivor form's three herbs
MEALKIT_STRUCT(HerbSlotVm) {
    MEALKIT_FIELD(std::string, name, {}, "약초 이름");
    MEALKIT_FIELD(mealkit::Color, color, {}, "약초 색");
    MEALKIT_FIELD(bool, have, false, "가짐");
};

// One activated or passive perk of mine (bottom right, like DbD's perk row)
MEALKIT_STRUCT(PerkChipVm) {
    MEALKIT_FIELD(std::string, name, {}, "퍽 이름");
    MEALKIT_FIELD(std::string, icon, {}, "퍽 아이콘 (assets/ui/icons/perk_<id>.png, art/ui/make_perk_icons.py)");
    MEALKIT_FIELD(mealkit::Color, color, {}, "종류 색 (술래 / 기동력 / 변수)");
    MEALKIT_FIELD(bool, working, false, "지금 내 역할에서 작동함");
    MEALKIT_FIELD(bool, notWorking, true, "작동하지 않음 (회색)");
};

// One line of the event feed (right middle, like DbD's score popups)
MEALKIT_STRUCT(FeedLineVm) {
    MEALKIT_FIELD(std::string, text, {}, "내용");
};

// assets/ui/hud.ui. The chat fields are filled by the screen flow (app/Flow.cpp)
MEALKIT_VIEWMODEL(HudVm) {
    MEALKIT_FIELD(mealkit::f32, timeLeft, 0.0f, "남은 시간 (초)");
    MEALKIT_FIELD(bool, endgame, false, "막판 단축됨");
    MEALKIT_FIELD(mealkit::u32, countdown, 0, "시작 카운트다운 (초, 0이면 없음)");
    MEALKIT_LIST(PlayerRowVm, players, 8, "참가자 (술래, 생존자, 탈출 순)");
    MEALKIT_FIELD(bool, playing, false, "판 진행 중");
    MEALKIT_FIELD(bool, meTagger, false, "나는 술래");
    MEALKIT_FIELD(bool, meSurvivor, false, "나는 생존자");
    MEALKIT_FIELD(std::string, myState, {}, "내 상태 (건강/취약/기절, 묶임, 후딜)");
    MEALKIT_FIELD(mealkit::f32, progress, 0.0f, "진행 링 (0~1: 교체, 치료, 내 회복)");
    MEALKIT_FIELD(bool, showProgress, false, "진행 링 보임");
    MEALKIT_FIELD(std::string, progressLabel, {}, "진행 링 이름");
    MEALKIT_FIELD(mealkit::f32, attackReady, 1.0f, "술래 공격 준비 (0~1)");
    MEALKIT_FIELD(mealkit::f32, abilityReady, 1.0f, "술래 고유 능력 준비 (0~1)");
    MEALKIT_FIELD(std::string, abilityName, {}, "고유 능력 이름");
    MEALKIT_FIELD(std::string, perks, {}, "지금 작동하는 퍽 이름들");
    MEALKIT_LIST(PerkChipVm, perkChips, 3, "내 퍽 3개 (술래, 기동력, 변수 순)");
    MEALKIT_LIST(FeedLineVm, feed, 5, "이벤트 피드 (오래된 것이 위)");
    MEALKIT_FIELD(std::string, objective, {}, "목표 문구");
    MEALKIT_FIELD(std::string, survivorsLeft, {}, "남은 생존자 문구");
    MEALKIT_FIELD(bool, bannerTagger, false, "술래 배너 보임 (역할이 정해진 직후 잠깐)");
    MEALKIT_FIELD(bool, bannerSurvivor, false, "생존자 배너 보임 (역할이 정해진 직후 잠깐)");
    MEALKIT_FIELD(mealkit::f32, exhaust, 0.0f, "남은 탈진 (0~1, 0이면 없음)");
    MEALKIT_FIELD(bool, exhausted, false, "탈진 중");
    MEALKIT_FIELD(mealkit::f32, terror, 0.0f, "공포 (0~1: 가장 가까운 술래가 공포 반경 안에서 가까울수록)");
    MEALKIT_FIELD(std::string, setName, {}, "내 캐릭터 세트 폼 이름");
    MEALKIT_LIST(HerbSlotVm, herbs, 3, "내 약초 3칸 (생존자)");
    MEALKIT_FIELD(mealkit::f32, stir, 0.0f, "가마솥 개인 진행 (0~1)");
    MEALKIT_FIELD(bool, showStir, false, "가마솥 진행 보임 (약초를 다 모았거나 진행이 있음)");
    // Interaction prompts (bottom center): key + action for the primary button and for Space. Gray with a reason when it can't be done
    MEALKIT_FIELD(bool, prompt1, false, "첫 번째 프롬프트 보임 (주 버튼)");
    MEALKIT_FIELD(std::string, prompt1Key, {}, "첫 번째 프롬프트 키 이름");
    MEALKIT_FIELD(std::string, prompt1Text, {}, "첫 번째 프롬프트 행동 이름");
    MEALKIT_FIELD(bool, prompt1Blocked, false, "첫 번째 프롬프트를 지금은 할 수 없음");
    MEALKIT_FIELD(bool, prompt2, false, "두 번째 프롬프트 보임 (Space)");
    MEALKIT_FIELD(std::string, prompt2Key, {}, "두 번째 프롬프트 키 이름");
    MEALKIT_FIELD(std::string, prompt2Text, {}, "두 번째 프롬프트 행동 이름");
    MEALKIT_FIELD(bool, prompt2Blocked, false, "두 번째 프롬프트를 지금은 할 수 없음");
    MEALKIT_FIELD(bool, skill, false, "타이밍 입력 중");
    MEALKIT_FIELD(mealkit::f32, skillNeedle, 0.0f, "바늘 위치 (0~1)");
    MEALKIT_FIELD(mealkit::f32, skillBefore, 0.0f, "성공 구역 앞 (0~1)");
    MEALKIT_FIELD(mealkit::f32, skillGreat, 0.0f, "대성공 구간 길이 (0~1, 성공 구역 앞쪽)");
    MEALKIT_FIELD(mealkit::f32, skillZone, 0.0f, "성공 구역 나머지 길이 (0~1)");
    MEALKIT_FIELD(bool, skillWarn, false, "타이밍 입력 예고 중 (바늘 출발 전)");
    MEALKIT_FIELD(bool, stirPaused, false, "타이밍 실패로 멈춤");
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

// State → HUD (every frame). local = my player slot
void fillHud(const World& world, u32 local, const SeatNames& names, const PlayerColors& colors, const mealkit::loc::Strings& strings,
             const mealkit::input::Actions& actions, HudVm& vm);
// The key shown for an input action (its first binding on the device last used: "LMB", "Space", "RT" ...)
std::string bindingLabel(const mealkit::input::Actions& actions, std::string_view action);

} // namespace fusetag
