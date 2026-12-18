# 05. 게임 플레이와 밸런스 (요청 3-1, 3-2)

> **상태 (2026-12-19):** 구현·커밋됨(`docs/START_HERE.md` 1절 표, 커밋 `3ee6e31`·`9a2c0c0`; 항목별 대조는 안 함). 밸런스 항목 중 약초·개인 진행·캐비닛에 관한 서술은 규칙 v3(`docs/RULES_V3.md`)로 바뀌었다.

값은 `assets/game.tuning`(필드 선언 `source/sim/Tuning.h`), 퍽은 `assets/tables/perks.table`. 바꾸면 콘텐츠 해시가 바뀐다.

## 1. 이동 속도 (+1.1%, 결정 1)

| 필드 | 지금 | 변경 |
|---|---|---|
| `survivorRun` | 4.0 | 4.044 |
| `walk` | 2.26 | 2.285 |
| `crouch` | 1.13 | 1.142 |
| `crawl` | 0.7 | 0.708 |
| `taggerSpeed` | 4.6 | 4.651 |
| `statueSpeed` | 3.0 | 3.033 |

- 술래·생존자 비율 유지(4.6 / 4.0 = 115%). "1.1배"로 확정되면 같은 표를 ×1.1로.
- 대안: 필드 하나 `speedScale` 1.011을 두고 모든 속도에 곱함 → 이후 조정이 쉬움(권장).

## 2. 넘기·장막

| 필드 | 지금 | 변경 |
|---|---|---|
| `vaultFast` 생존자 빠른 넘기 | 0.55초 | **0.5초** |
| `vaultRun` 생존자 중간 넘기 | 0.9초 | 0.9초 |
| `vaultWalk` 생존자 느린 넘기 | 1.6초 | **1.5초** |
| `vaultTagger` 술래 넘기 | 1.7초 | 1.7초 |
| `barrierBreak` 장막 제거 | 2.5초 | **2.34초** (DbD 판자 부수기와 같음) |

- 빠른 넘기 조건(`vaultFastAngle` 30°, `vaultFastRunup` 0.4초)은 유지.
- 넘기 애니메이션 길이를 시간에 맞춰 재생 속도 조절(뷰).
- 테스트: `tests/window_rules.scenario`, `tests/barrier_rules.scenario` 기대값 갱신(`--update-expected`) 후 차이가 이 표뿐인지 확인.

## 3. 퍽과 탈진 (결정 2, 3)

### 3.1 지금

- 탈진 퍽: Dash, Breakfall, Leap, Shadow Step, Dead Hard(`sim/Perks.cpp:3`). 사용하면 `exhaustTime` 50초 탈진.
- 2차 변경으로 탈진은 **달려도 매 틱 줄어듦**(`sim/Info.cpp:69`).

### 3.2 변경

- **기동력 퍽 쿨타임 감소**: `exhaustTime` 50 → **40초**.
- **탈진 중 달리면 줄지 않음**: `Info.cpp:69`를 `if (p.exhaust > 0 && !p.running && --p.exhaust == 0)`로(DbD 원래 규칙). 2차 문서 1.4는 폐기 표시.
- **탈진과 쿨타임 로직 분리**: 지금은 `exhaust` 하나가 "탈진 상태"이자 "퍽 쿨타임". 분리:
  - `exhaust`(공유 탈진, 기동력 퍽 4종이 공유, 달리면 멈춤)
  - 퍽별 개인 쿨타임 `perkCooldown[slot][perk]`(`TickTimer`, 달리기와 무관하게 흐름) — 데드하드처럼 탈진을 쓰지 않는 퍽용
  - 퍽 정의 행에 `exhausts`(이미 있음, `Perks.cpp:79`)와 `cooldown` 열을 둘 다 두고, 어느 쪽을 쓰는지 데이터로 선택.
- **데드하드 탈진 없음**: `perks.table` 데드하드 행 `exhausts false`, 대신 **부상 1회당 1번**(건강으로 회복하면 재충전, `deadHardUsed` 플래그). 대안: 개인 쿨타임 60초.
  - `Perks.cpp:160` 조건의 `ready(world, slot)` → 데드하드 전용 조건으로, `exhaust(world, slot)` 호출 삭제.
- HUD: 퍽 아이콘 위 원형 쿨타임은 탈진 퍽 = 탈진 값, 데드하드 = 자체 상태. 달리는 동안 탈진이 멈춰 있음을 **일시정지 표시(‖)**로 다시 보여준다(2차에서 지운 것 복구).

### 3.3 테스트

- `tests/perks_a.scenario`, `perks_b.scenario` 갱신 + 신규: 탈진 중 300틱 달리기 → `exhaust` 그대로, 데드하드 사용 후 `exhaust == 0`, 같은 부상 상태에서 2회 사용 불가.
- 결정론 테스트 PASS.

## 4. 상태 효과 화면 구분 (3-3)

- 술래 = 보라 가장자리, 생존자 = 없음(04장 2절).
- 심장 박동 아이콘 새 디자인(09장 4절).
