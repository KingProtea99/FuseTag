# FuseTag 아트 디렉션

> 상태: 승인 (2026-12-08). 시각 자료(기준 장면 목업, 토큰 견본, 컴포넌트): `art/ui/art_direction.html`.
> 이 문서가 색·글자·UI 모양의 기준이다. `docs/DBD_OVERHAUL.md` 1장(아트 방향)과 7장(UI 스타일)의 색·스타일 부분은 이 문서로 대체한다 (배치와 에셋 출처는 그대로 유효).

**컨셉:** 달빛 학교의 술래잡기. 밤의 잉크 위에 의미 있는 색만 빛난다. 세계는 어둡고 차갑고, 역할과 위험만 채도를 가진다.

## 1. 디자인 기둥 (순서 = 우선순위)

| | 기둥 | 판단 질문 | 그래서 | 하지 않는 것 |
|---|---|---|---|---|
| I | **한눈에 읽힌다** | 0.5초 안에, 15m 밖에서 누가 술래고 누가 쓰러졌는지 아는가? | 역할은 색 + 모양(생존자 ●, 술래 ◆). 채도는 의미에만. HUD 최소 글자 18px(1080p) | 장식용 강조색, 글자만으로 구분되는 상태 |
| II | **달빛 속 추격** | 쫓기는 밤처럼 느껴지는가? | 푸른 잉크 바탕, 빛은 달빛·촛불 둘. 위험은 가장자리 비네트(`taggerEdge`, 지금 색은 술래 토큰의 보라 #8A4DE0). UI는 얇은 유리: 패널 최소, 모서리 직각 | 양피지·황동 프레임, 둥근 앱 카드, 사실적 고어 |
| III | **뒤집힌다** | 역할 교체가 가장 큰 순간으로 보이는가? | 가장 큰 글자·연출은 교체에만. 기절 = 곧 술래가 될 사람 → 술래 색 | 탈출·채집에 교체급 연출, 이벤트마다 화면 흔들기 |

충돌하면 I이 II를 이긴다 (분위기 때문에 상태가 안 읽히면 분위기를 줄인다). III은 연출의 크기만 정한다.

## 2. 색 토큰 (`assets/ui/theme.ui`)

규칙:
- `.ui` 파일에는 hex를 쓰지 않고 `$토큰`만 쓴다 (`tests/check_ui_tokens.cmake`가 빌드 때 검사, `error UI001`).
- 한 화면에서 의미색 면적은 10% 이하. 넓은 면적은 `tagger` 배너 배경과 비네트뿐.
- 플레이어 색(로비 8색)은 없어졌다(ROADMAP M6: 닉네임과 초상화로 구분). 원래는 가슴 띠와 이름표 견본에만 썼고 UI 토큰이 아니었다.
- 반투명이 필요하면 토큰을 따로 둔다(`scrim`, `line`, `tint*`). 화면에서 알파를 새로 만들지 않는다.

| 토큰 | 값 | 쓰는 곳 |
|---|---|---|
| `ink0` / `ink1` / `ink2` | #0A0D13 / #121722 / #1C2331 | 메뉴 바탕 / 패널 / 호버·선택 행 |
| `scrim` / `scrimStrong` / `scrimSoft` | #0A0D13B3 / #0A0D13E6 / #0A0D1366 | HUD 패널 / 모달·채팅 입력 / 아주 옅은 바탕 |
| `line` / `lineStrong` / `lineFaint` | #E6EBF538 / #E6EBF570 / #E6EBF514 | 구분선 / 활성 테두리 / 트랙·빈 칸 |
| `text` / `textDim` / `textMute` | #E6EBF5 / #9BA4B4 / #7A8597 | 본문 / 라벨 / 비활성 |
| `moon` / `tintMoon` | #9FB8FF / #9FB8FF1F | 포커스·선택·내 줄 / 내 줄 바탕 |
| `tagger` / `taggerText` / `tintTagger` | #8A4DE0 / #B98CFF / #8A4DE059 (`assets/ui/theme.ui`에서 확인. 이 문서의 처음 값은 진홍 #C8102E / #FF5A68 / #C8102E59였고, 지금 빨강은 `error` 토큰 #FF5A68) | 술래 면적(글자에는 쓰지 않음, 대비 4.0) / 술래 글자·아이콘·기절 / 교체 배너 바탕 |
| `survivor` / `tintSurvivor` | #2EC4B6 / #2EC4B640 | 생존자·건강·가마솥 진행 / 생존자 배너 바탕 |
| `vulnerable` | #F2A541 | 취약 |
| `escaped` | #E9C46A | 탈출·조형물 (금색은 탈출 전용) |
| `setFlame` / `setFrost` / `setShadow` / `setVine` | #F3722C / #8ECAE6 / #A06CF0 / #7FB35E | 세트 (그림자·덩굴은 UI용으로 밝힘; 월드 모델은 #7B2CBF / #6A994E) |
| `candle` | #FFB45A | 월드 조명 전용. UI에 쓰지 않는다 |

엔진 기본 화면이 쓰는 이름(`panel`, `panelStroke`, `accent`, `focus`, `button*`)은 위 토큰과 같은 값의 별칭으로 남긴다.

## 3. 글자

| 역할 | 글꼴 | 쓰는 곳 |
|---|---|---|
| 디스플레이 | 송명 (Song Myung, OFL) | 배너, 화면 제목, 결과. 문자열이 정해진 곳만 (STR001 서브셋) |
| 라틴 장식 | Cinzel (OFL) | 로고, 영문 장식 |
| 본문·수치 | Pretendard Medium + Bold (OFL) | 나머지 전부 |

theme.ui 글꼴 토큰: `font $display`(송명: 배너, 화면 제목, 카운트다운, 결과), `font $bold`(Pretendard Bold: 시간, 키캡). 나머지는 기본 Pretendard Medium.

크기 토큰 (1080p px, UI 배율이 곱해짐): `fontMicro 18` · `fontLabel 18` · `fontList 18` · `fontBody 20` · `fontTitle 28` · `fontBanner 40` · `fontDisplay 96`. `fontDisplay`는 역할 교체 배너에만.

## 4. 간격·모양·움직임

| 토큰 | 값 |
|---|---|
| `space1`–`space7` | 4 8 12 16 24 32 48 |
| `safe` | 32 (화면 가장자리) |
| `radius` / `radiusChip` / `radiusRound` | 0 / 2 / 999 (원형 견본·초상만) |
| `stroke` / `strokeBold` | 1 / 1.5 |
| `barHeight` | 4 (모든 진행 바) |
| 움직임 (ms, `view.tuning`/코드) | 호버 120 · 패널 200 · 목록 칸 이동(교체) 500 · 배너 유지 1500 (교체 2500) · 피드 한 줄 4000 |

## 5. 컴포넌트

화면은 이 부품을 조합만 한다. 모양은 `art/ui/art_direction.html` 견본 그대로.

| 컴포넌트 | 규칙 |
|---|---|
| KeyCap | 1.5px `text` 테두리, `scrim` 바탕, 18px. 키 이름은 입력 설정에서 |
| Prompt | 키캡 + 행동 이름(20px) + 흰 진행 바. 패널 없음 |
| ProgressBar | `barHeight`, 트랙 `lineFaint`, 채움 = 의미색 |
| RosterRow | 높이 40: 세트 세로선 3px(`sets.table` `uiColor`) · 상태 아이콘 · 플레이어 색 띠 12×4 · 이름(18) · 상태 글자(14, 의미색). 내 줄은 `tintMoon`. 생존자 → 탈출 → 술래(머리글 아래) 순 |
| StateIcon | 건강 ● `survivor` · 취약 ◉(고리 + 점) `vulnerable` · 기절 ⊘ `taggerText` · 탈출 ■ `escaped` · 술래 ◆ `taggerText` (엔진에 삼각형이 없어 회전한 사각형) |
| PerkDiamond | 48px 마름모 + 30px 선 아이콘(`assets/ui/icons/perk_<id>.png`, 24단위 격자·선 굵기 2, `art/ui/make_perk_icons.py`, `tint $text`). 준비 = `text` 테두리, 역할에 안 맞음 = 35% + `textMute`. 탈진·능력 쿨다운은 위의 막대 |
| HerbSlot | 가진 것: 약초 발광색 마름모 + 이름. 없는 것: 점선 테두리, `textMute` 이름 |
| Banner | 화면 위 1/3. 교체만 `fontDisplay` + `tintTagger` 바탕, 나머지 `fontBanner` |

마름모·상태 아이콘은 mkui 도형(`rotation`, `stroke`, `radius`)으로 그린다. 퍽 그림은 `assets/ui/icons/`의 PNG(스크립트로 생성)이고, 원형 쿨다운(호)과 원형 QTE 링은 엔진 작업으로 분리. 공통 스타일(`hudPanel`, `hudText`, `keycap`, `track`, `trackFill`, `label`, `hudButton`)은 `theme.ui`에 있다.

## 6. 월드

- 빛은 두 가지: 차가운 달빛(디렉셔널, `sunColor 0.32 0.4 0.66`, 낮은 고도) + 따뜻한 촛불(가마솥마다 `point_light` #FFB45A). 하늘·안개는 짙은 남색. LUT `assets/lut/moonlight.cube` (`art/lut/make_moonlight_lut.py`: 어두운 곳은 달빛 쪽, 밝은 곳은 촛불 쪽, 채도 15% 낮춤).
- 환경은 채도 낮은 청회색 돌·짙은 나무. 채도는 캐릭터·상호작용 물체·약초 발광에만.
- 소품 교체보다 조명·LUT가 먼저 (톤 통일 효과가 더 크다).
