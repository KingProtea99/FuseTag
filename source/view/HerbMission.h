#pragma once

#include "view/ViewTuning.h"

#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"

#include <string>

// Herb missions (docs/IMPROVEMENTS_2026-12-09b.md 4.1): one minigame per herb, played on the local screen while the simulation keeps
// the slot on Action::Gather. The result goes to the simulation as a HerbMission command (GameSession). Each herb has its own screen,
// assets/ui/herb_<name>.ui, bound to the same view model. Board coordinates: the mission window is 640 x 480, origin at its top left.
namespace fusetag {

inline constexpr mealkit::u32 kMissionKinds = 6; // herbs in tables/herbs.table, in row order (moonpetal ... wispbloom)
inline constexpr mealkit::f32 kMissionWidth = 640.0f;
inline constexpr mealkit::f32 kMissionHeight = 480.0f;

// A point to click, drag through or catch (frost cracks, stars, wisps)
MEALKIT_STRUCT(MissionDotVm) {
    MEALKIT_FIELD(mealkit::f32, x, 0.0f, "가로 (보드, 왼쪽 위 기준으로 보정됨)");
    MEALKIT_FIELD(mealkit::f32, y, 0.0f, "세로");
    MEALKIT_FIELD(bool, lit, false, "빛남 (차례 보여주기, 지나감)");
    MEALKIT_FIELD(bool, done, false, "끝남 (깨짐, 잡힘)");
    MEALKIT_FIELD(std::string, label, {}, "번호");
};

MEALKIT_VIEWMODEL(HerbMissionVm) {
    MEALKIT_FIELD(mealkit::f32, cursorX, 0.0f, "커서 가로 (보드)");
    MEALKIT_FIELD(mealkit::f32, cursorY, 0.0f, "커서 세로 (보드)");
    MEALKIT_FIELD(bool, cursorDown, false, "버튼을 누르고 있음");
    MEALKIT_FIELD(mealkit::f32, progress, 0.0f, "진행 (0~1)");
    MEALKIT_FIELD(mealkit::f32, danger, 0.0f, "위험 (0~1: 열기, 비명, 틀린 수)");
    MEALKIT_FIELD(bool, success, false, "성공");
    MEALKIT_FIELD(bool, fail, false, "실패");
    MEALKIT_FIELD(bool, playing, true, "진행 중 (결과 전)");
    // The see-through pointer that shows what to do (docs/IMPROVEMENTS_2026-12-09c/07_QUEST_UI.md 1): until the first input, and again
    // after ghostIdle seconds without any
    MEALKIT_FIELD(bool, ghost, false, "시범 커서 보임");
    MEALKIT_FIELD(bool, ghostDown, false, "시범 커서가 왼쪽 버튼을 누름");
    MEALKIT_FIELD(mealkit::f32, ghostX, 0.0f, "시범 커서 끝 가로 (보드)");
    MEALKIT_FIELD(mealkit::f32, ghostY, 0.0f, "시범 커서 끝 세로 (보드)");
    // Moonpetal
    MEALKIT_FIELD(mealkit::f32, flowerX, 0.0f, "달꽃잎: 꽃 가로");
    MEALKIT_FIELD(mealkit::f32, flowerY, 0.0f, "달꽃잎: 꽃 세로");
    MEALKIT_FIELD(bool, aligned, false, "달꽃잎: 달빛이 꽃에 닿음");
    // Embermoss
    MEALKIT_FIELD(mealkit::f32, bandLow, 0.5f, "불씨이끼: 초록 구간 시작 (0~1)");
    MEALKIT_FIELD(mealkit::f32, bandWidth, 0.2f, "불씨이끼: 초록 구간 폭 (0~1)");
    MEALKIT_FIELD(bool, inBand, false, "불씨이끼: 초록 구간 안");
    MEALKIT_FIELD(mealkit::f32, pop, 1.0f, "불씨이끼: 바람을 불면 불씨가 커짐 (크기 배율)");
    // Frostroot
    MEALKIT_FIELD(bool, showing, false, "서리뿌리: 차례를 보여주는 중");
    // Mandrake
    MEALKIT_FIELD(mealkit::f32, rise, 0.0f, "만드라고라: 올라온 높이 (보드, 위가 -)");
    MEALKIT_FIELD(mealkit::f32, shake, 0.0f, "만드라고라: 떨림 가로 (보드)");
    MEALKIT_FIELD(bool, shiver, false, "만드라고라: 떠는 중 (당기면 비명)");
    MEALKIT_LIST(MissionDotVm, dots, 6, "서리뿌리 금, 별버섯 별, 도깨비꽃 불");
};

class MissionGame {
public:
    enum class Result : mealkit::u8 { None, Success, Fail };

    void start(mealkit::u32 herb, mealkit::u32 source, mealkit::u32 seed, const MissionTuning& t);
    void stop() { m_active = false; }
    // mouse: pixels moved this frame (look axis, up is +); down / pressed: the primary button
    // pointer: the OS pointer in board units (GameSession: ui.screenToBoard), absent when the pointer isn't usable (result shown, window out of focus)
    void update(mealkit::f32 dt, const mealkit::Vec2* pointer, bool down, bool pressed, const MissionTuning& t);

    bool active() const { return m_active; }
    mealkit::u32 herb() const { return m_herb; }
    mealkit::u32 source() const { return m_source; }
    Result result() const { return m_result; }
    mealkit::f32 elapsed() const { return m_elapsed; }
    mealkit::f32 resultAge() const { return m_resultAge; }
    HerbMissionVm vm;

private:
    mealkit::f32 random01();
    void scatter(mealkit::u32 count, const MissionTuning& t); // non-overlapping dots in the play area
    void finish(Result r);

    bool m_active = false;
    mealkit::u32 m_herb = 0, m_source = 0;
    mealkit::u32 m_rng = 1;
    Result m_result = Result::None;
    mealkit::f32 m_elapsed = 0.0f, m_resultAge = 0.0f;
    mealkit::Vec2 m_cursor;
    mealkit::f32 m_meter = 0.0f, m_hold = 0.0f; // heat / scream; time on target / pulled pixels
    mealkit::u32 m_step = 0, m_mistakes = 0;    // next crack / star / caught wisps
    mealkit::f32 m_base = 0.0f, m_phase[6] = {};
    mealkit::Vec2 m_dot[6];     // centres of the dots (vm.dots holds them shifted by the dot's half size)
    mealkit::f32 m_timer = 0.0f, m_puff = 0.0f; // frost: showing the order; mandrake: until the next shiver or its end
    mealkit::f32 m_idle = 0.0f;                 // seconds since the last input (mouse moved or button)
    bool m_havePointer = false;                 // the cursor has met the pointer (the first frame jumps there without a move)
    bool m_touched = false;                     // any input since the window opened
    void updateGhost(const MissionTuning& t);
};

} // namespace fusetag
