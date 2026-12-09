#pragma once

#include "view/Hud.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/session/Session.h"

#include <string>

// View models of the screen flow (title → menu → join → lobby → loading → match (pause, results) → lobby). assets/ui/*.ui binds by field name.
// Which screen to open and button handling are in app/Flow.cpp. Screens only read these values; only input widgets (name, address, chat, ready, choice) write their own fields.
namespace fusetag {

MEALKIT_VIEWMODEL(TitleVm) {
    MEALKIT_FIELD(std::string, version, {}, "엔진 버전");
};

MEALKIT_VIEWMODEL(MenuVm) {
    MEALKIT_FIELD(std::string, playerName, {}, "내 이름 (글자 입력, 로비에 보인다)");
    MEALKIT_FIELD(bool, onlineAvailable, false, "온라인(Steam) 방을 만들 수 있다");
    MEALKIT_FIELD(std::string, error, {}, "방금 실패한 이유");
};

MEALKIT_STRUCT(RoomRowVm) {
    MEALKIT_FIELD(std::string, hostName, {}, "방장 이름");
    MEALKIT_FIELD(std::string, players, {}, "인원 (2/4)");
    MEALKIT_FIELD(std::string, address, {}, "주소");
    MEALKIT_FIELD(bool, compatible, true, "같은 버전 (아니면 들어갈 수 없다)");
    MEALKIT_FIELD(std::string, note, {}, "들어갈 수 없는 이유 (버전이 다름, 데이터가 다름)");
};

MEALKIT_VIEWMODEL(JoinVm) {
    MEALKIT_FIELD(std::string, address, {}, "주소 (글자 입력)");
    MEALKIT_LIST(RoomRowVm, rooms, 12, "같은 네트워크의 방");
    MEALKIT_FIELD(bool, noRooms, true, "찾은 방이 없다");
    MEALKIT_FIELD(std::string, error, {}, "방금 실패한 이유");
};

MEALKIT_STRUCT(LobbyRowVm) {
    MEALKIT_FIELD(std::string, name, {}, "이름");
    MEALKIT_FIELD(std::string, choice, {}, "로비에서 고른 것 (비면 없음)");
    MEALKIT_FIELD(bool, ready, false, "준비");
    MEALKIT_FIELD(bool, host, false, "방장");
    MEALKIT_FIELD(bool, you, false, "나");
    MEALKIT_FIELD(std::string, ping, {}, "호스트와의 왕복 시간 (\"45 ms\", 방장·혼자는 비어 있다)");
    MEALKIT_FIELD(std::string, input, {}, "입력 장치 (키보드/마우스, 게임패드, 터치. 혼자는 비어 있다)");
};

// A card to pick in the lobby (docs/IMPROVEMENTS_2026-12-09c/09_UI_ART.md 2, 3): a set's portrait card or a perk's diamond
MEALKIT_STRUCT(PickCardVm) {
    MEALKIT_FIELD(std::string, icon, {}, "그림 (초상화, 퍽 아이콘)");
    MEALKIT_FIELD(std::string, name, {}, "이름");
    MEALKIT_FIELD(bool, selected, false, "내가 고름");
};

MEALKIT_VIEWMODEL(LobbyVm) {
    MEALKIT_FIELD(std::string, title, {}, "방 이름 (혼자 / 주소 / Steam)");
    MEALKIT_FIELD(bool, connecting, false, "아직 접속 중");
    MEALKIT_FIELD(bool, isHost, false, "내가 방장");
    MEALKIT_FIELD(bool, offline, false, "혼자 하기");
    MEALKIT_FIELD(bool, online, false, "Steam 로비 (친구 초대)");
    MEALKIT_FIELD(bool, ready, false, "내 준비 (토글)");
    MEALKIT_FIELD(bool, hasChoice, false, "로비에서 고를 것이 있다 (FlowGame::choices)");
    MEALKIT_FIELD(mealkit::u32, choice, 0, "내가 고른 것 (선택, FlowGame::choices 번호)");
    MEALKIT_FIELD(mealkit::u32, perk1, 0, "내가 고른 술래 퍽 (술래 퍽 4개 중 번호)");
    MEALKIT_FIELD(mealkit::u32, perk2, 0, "내가 고른 기동력 퍽 (4개 중 번호)");
    MEALKIT_FIELD(mealkit::u32, perk3, 0, "내가 고른 변수 퍽 (4개 중 번호)");
    MEALKIT_FIELD(std::string, perk1Desc, {}, "고른 술래 퍽 설명");
    MEALKIT_FIELD(std::string, perk2Desc, {}, "고른 기동력 퍽 설명");
    MEALKIT_FIELD(std::string, perk3Desc, {}, "고른 변수 퍽 설명");
    MEALKIT_FIELD(bool, canStart, false, "시작할 수 있다 (모두 준비)");
    MEALKIT_FIELD(bool, waiting, false, "방장이 시작하기를 기다린다");
    MEALKIT_FIELD(bool, needReady, false, "방장: 모두 준비하기를 기다린다");
    MEALKIT_FIELD(std::string, slowWarning, {}, "핑이 입력 지연 상한보다 큰 사람 (매치가 멈칫거린다)");
    MEALKIT_FIELD(std::string, version, {}, "게임 버전 (v0.1.0 (커밋))");
    MEALKIT_LIST(LobbyRowVm, players, mealkit::session::kMaxPlayers, "플레이어");
    // Pictures instead of select boxes: set cards (portraits), perk diamonds; the chosen one is described beside them
    MEALKIT_LIST(PickCardVm, sets, 8, "세트 카드 (초상화)");
    MEALKIT_LIST(PickCardVm, perks1, 4, "술래 퍽 마름모");
    MEALKIT_LIST(PickCardVm, perks2, 4, "기동력 퍽 마름모");
    MEALKIT_LIST(PickCardVm, perks3, 4, "변수 퍽 마름모");
    MEALKIT_FIELD(std::string, setName, {}, "고른 세트 이름");
    MEALKIT_FIELD(std::string, setMonster, {}, "고른 캐릭터가 술래일 때의 괴물 모습 (\"술래가 되면: 늑대인간\")");
    MEALKIT_FIELD(std::string, setAbility, {}, "고른 캐릭터의 술래 능력 이름");
    MEALKIT_FIELD(std::string, setAbilityDesc, {}, "고른 캐릭터의 술래 능력 설명");
    // Two pages: character and perks (tabs)
    MEALKIT_FIELD(bool, pagePerks, false, "퍽 페이지를 보는 중");
    MEALKIT_FIELD(bool, pageCharacter, true, "캐릭터 페이지를 보는 중");
    MEALKIT_FIELD(std::string, setSurvivorPortrait, {}, "고른 세트 생존자 초상화 (큰 미리보기)");
    MEALKIT_FIELD(std::string, setTaggerPortrait, {}, "고른 세트 술래 초상화");
    MEALKIT_FIELD(std::string, perk1Name, {}, "고른 술래 퍽 이름");
    MEALKIT_FIELD(std::string, perk2Name, {}, "고른 기동력 퍽 이름");
    MEALKIT_FIELD(std::string, perk3Name, {}, "고른 변수 퍽 이름");
    MEALKIT_LIST(ChatLineVm, chat, 8, "채팅 (최근)");
    MEALKIT_FIELD(std::string, chatDraft, {}, "보낼 채팅 (글자 입력)");
};

MEALKIT_VIEWMODEL(PauseVm) {
    MEALKIT_FIELD(bool, offline, false, "혼자 하기 (게임이 멈춘다)");
    MEALKIT_FIELD(bool, isHost, false, "방장 (로비로 돌아갈 수 있다)");
};

MEALKIT_STRUCT(ResultRowVm) {
    MEALKIT_FIELD(mealkit::u32, rank, 1, "순위");
    MEALKIT_FIELD(std::string, name, {}, "이름");
    MEALKIT_FIELD(mealkit::u32, score, 0, "점수 (게임이 정한 수, FlowGame::score)");
    MEALKIT_FIELD(bool, you, false, "나");
    MEALKIT_FIELD(bool, winner, false, "1위");
};

MEALKIT_VIEWMODEL(ResultsVm) {
    MEALKIT_LIST(ResultRowVm, rows, mealkit::session::kMaxPlayers, "순위");
    MEALKIT_FIELD(bool, isHost, false, "방장 (로비로 버튼)");
    MEALKIT_FIELD(mealkit::u32, secondsLeft, 0, "자동으로 로비로 돌아가기까지 (방장)");
};

MEALKIT_VIEWMODEL(MessageVm) {
    MEALKIT_FIELD(std::string, title, {}, "제목 (끊김 / 들어갈 수 없음)");
    MEALKIT_FIELD(std::string, text, {}, "알림 (끊긴 이유)");
};

} // namespace fusetag
