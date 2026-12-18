# 01. 레퍼런스: DbD Backwater Swamp 조사 + 자료집

> **상태 (2026-12-19):** 조사·자료집 계획 문서로 끝남(기록). 구현 상태는 `README.md`와 `07_EXECUTION_2026-12-14.md`.

## 1. 조사 결과 (2026-12-10, 출처 표기)

Backwater Swamp는 DbD의 렐름(맵 묶음)으로 맵 2개(The Pale Rose, Grim Pantry)로 되어 있다. 2016-12 "Of Flesh and Mud" 챕터로 나왔고 색은 "진흙 갈색 + 바랜 회색", 배경은 바이유(미국 남부 늪)로 추정된다. [BS]

### 1.1 The Pale Rose [PR]

| 항목 | 내용 |
|---|---|
| 크기 | 161 타일(8 × 8 m 기준), 약 10,300 m² (≈ 101 m 사방). 원래 215 타일 → 패치 2.3.0에서 줄임. "한 번 줄인 걸로 부족해서" 두 번 줄이고 랜드마크끼리 가깝게 옮김 |
| 주 건물 | 중간 크기 2층 **외륜 증기선**. 바깥 계단 3개, 아래층 출입구 4개, 위층 창문 넘기 2개, 위층에 발전기·상자. 지하로 가는 계단이 있을 수 있음 |
| 보조 랜드마크 | **새우잡이 배**(항상 나옴): 옆면 출입구 2개, 나무 경사로 또는 창문으로 갑판에 오름 |
| 연출 | 위층 발전기 수리 시 무적(foghorn)이 울림. 배 옆을 지나면 까마귀 떼가 한꺼번에 우는 "Crow Bomb" |
| 불만 | 원래 크기가 너무 커서 기동력 약한 살인마에게 불리 → 축소 |

### 1.2 Grim Pantry [GP]

| 항목 | 내용 |
|---|---|
| 크기 | 168 타일, 약 10,750 m² (원래 178) |
| 랜드마크 2 | **Pantry**: 크고 트인 2층 건물, 우리·해골, 계단 여러 개, 사물함 6. **Cursed Cabin**: 중간 2층 건물, 옆 계단이 주 출입구 |
| 장치 | 위층 발전기를 고치면 바깥 수문이 열려 아래층 출입이 쉬워짐 |
| 설정 | "물이 빠지자 바닥 밑이 드러났다", 장대(stilts)가 우리의 창살 역할 — **물 빠진 늪 + 장대 집** |
| 불만 | 중앙(저장고 앞)이 비어 있고 판자가 적다는 의견(BHVR 포럼) [F] |

### 1.3 렐름 공통 [BS]

- **선착장(pier)**이 두 맵 모두에 나오는 공통 랜드마크.
- 베타 시제품 "Paradise Creek"은 맵 하나에 증기선·새우잡이 배·저장고·오두막·마을 건물(폐기)과 "Blood Willow" 나무(미출시)를 모두 담았었다 → 처음엔 **한 맵에 랜드마크를 몰아넣었다가 둘로 나눔**.
- 패치 2.5.0: 부들(bulrush) 높이를 낮춰 **시야 개선** — 늪의 수풀이 너무 높으면 추격이 안 보인다는 교훈.
- 패치 9.2.0~9.3.0: "데드 존"(쓸 구조물이 없는 빈 땅)을 줄이려 판자 수·분포 조정, 판자 루프 안전도 하향, 창문과 판자 사이 거리 균형.

### 1.4 DbD 레벨 디자인 일반 [UE][SH][GD]

- 초기 맥밀런 농장에서 절차적 맵 생성이 중요하다는 걸 발견, 처음엔 100% 절차였다가 "절차적 ≠ 완전 무작위"로 정리(크리에이티브 디렉터 데이브 리처드). → **고정 랜드마크 + 규칙 있는 무작위 타일**.
- 절차 요소는 생존자의 탐색·협동을 끌어낸다.
- 리마스터(The Realm Beyond)는 "작은 소품 추가, 소품 자체의 디테일, 고해상도 텍스처"로 오래된 맵을 살렸다 — 구조보다 **밀도**가 오래된 느낌을 지운다.

### 1.5 우리에게 가져올 원리 → 02장에서 구체화

1. **주 건물 1 + 항상 나오는 보조 랜드마크 1~3**이 맵의 방향 감각을 만든다.
2. 랜드마크는 **2층 + 바깥 계단 여러 개 + 위층 창문** → 높이 차가 추격 선택지가 된다.
3. **물 빠진 지형**: 평지가 아니라 진흙 둔덕과 낮은 수로. 장대 집 아래가 통로가 된다.
4. **수풀은 낮게**(허리 아래). 시야를 막는 건 나무 줄기·구조물이지 풀이 아니다.
5. **데드 존 금지**, 크기는 처음부터 작게(DbD도 두 번 줄였다).
6. 오래돼 보이지 않으려면 **소품 밀도와 디테일**.

### 출처

- [PR] The Pale Rose — https://deadbydaylight.wiki.gg/wiki/The_Pale_Rose
- [GP] Grim Pantry — https://deadbydaylight.wiki.gg/wiki/Grim_Pantry
- [BS] Backwater Swamp — https://deadbydaylight.wiki.gg/wiki/Backwater_Swamp
- [F] BHVR 포럼 "Grim Pantry (Backwater Swamp)" — https://forums.bhvr.com/dead-by-daylight/discussion/406882/grim-pantry-backwater-swamp
- [UE] Unreal Engine 개발자 인터뷰 — https://www.unrealengine.com/developer-interviews/living-through-dead-by-daylight
- [SH] Shacknews "Embrace chaos: the origin of Dead by Daylight" — https://www.shacknews.com/article/150907/embrace-chaos-the-origin-of-dead-by-daylight?page=7 , The Realm Beyond 인터뷰 — https://shacknews.com/article/122846/dead-by-daylight-the-realm-beyond-interview-breathing-new-light-life-into-the-chase
- [GD] Game Developer "Crafting an asymmetric multiplayer horror experience in Dead by Daylight" — https://gamedeveloper.com/design/crafting-an-asymmetric-multiplayer-horror-experience-in-i-dead-by-daylight-i-
- 확인 못 한 것: 타일 단위 배치도, 조명 설정값, 공식 늪 컨셉아트(ArtStation 검색에서 없음; 공식 아트북 *The Art and Lore of Dead by Daylight*에 있을 가능성).

## 2. 레퍼런스 자료집 (작업 전에 모을 것)

**원칙**: 남의 이미지는 `art/reference/`에 **보관만** 하고(git 제외, `.gitignore`), 게임에 들어가는 그림·텍스처에는 쓰지 않는다. 출처 URL을 파일 이름 옆 `sources.txt`에 남긴다. 보드는 **PureRef**(무료) 한 파일(`art/reference/moonmire.pur`)로.

### 2.1 보드 구성 (6장)

| 보드 | 모을 것 | 검색어 (ArtStation·Pinterest·Flickr CC) |
|---|---|---|
| A. 구조·실루엣 | 늪 맵의 큰 형태: 기운 배, 장대 집, 고목 | "bayou shack stilts", "beached paddle steamer", "ship graveyard mud", "cypress swamp aerial" |
| B. 게임 레퍼런스 | DbD 늪 맵 플레이 캡처(직접 찍은 것), 스타일라이즈드 늪 | "Dead by Daylight Pale Rose", "Grim Pantry gameplay", "stylized swamp environment", "Sea of Thieves shipwreck", "Fable swamp" |
| C. 형태 언어 | 과장되고 기운 형태, 동화 같은 실루엣 | "Tim Burton architecture", "Little Nightmares environment", "Don't Starve swamp", "crooked house concept" |
| D. 재질 | 젖은 진흙, 이끼 낀 나무, 녹슨 쇠, 깨진 유리, 밧줄 | "wet mud texture reference", "cypress bark macro", "rotten planks", "algae on wood" |
| E. 빛·분위기 | 달빛 + 안개 + 촛불, 나무 사이 빛줄기 | "moonlight fog swamp night photography", "lantern in fog", "god rays through cypress" |
| F. 식생 | 사이프러스 무릎뿌리, 늘어진 이끼, 부들, 연잎 | "cypress knees", "spanish moss", "bulrush cattail", "duckweed" |

### 2.2 직접 찍을 것

- DbD(소유 시) Pale Rose·Grim Pantry에서 **같은 높이(눈높이 1.6 m) 캡처 20장**: 랜드마크까지 거리별(10/25/50 m), 안개 속 실루엣, 지면 기복, 타일 사이 간격. 측정용으로만 쓰고 공개하지 않는다.
- 같은 위치에서 FuseTag 지금 캡처(`art/maps/moonmire_now.png`)와 나란히 놓아 "밀도·높이·안개" 차이를 수치로 적는다.

### 2.3 CC0 실사 소스 (텍스처 원료, 게임에 써도 되는 것)

| 출처 | 쓸 것 | 라이선스 |
|---|---|---|
| Poly Haven | 진흙·이끼·나무껍질 스캔, 밤 HDRI | CC0 |
| ambientCG | 판자·밧줄·녹슨 금속 PBR | CC0 |
| Quaternius / KayKit | 형태 참고·임시 대체 | CC0 |

실사 스캔은 그대로 쓰지 않고 **색을 단순화**(Material Maker/Substance에서 팔레트 맵핑)해 스타일에 맞춘다(03 §5).
