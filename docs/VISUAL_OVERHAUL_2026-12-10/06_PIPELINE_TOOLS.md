# 06. 도구·워크플로우·엔진 선행 작업

> **상태 (2026-12-19):** 부분 구현. 엔진 선행 작업 표(E1~E6) 중 E1 메시 충돌(엔진 P6, 엔진 `docs/CHANGELOG.md` "Model mesh collision (2026-12-14)")과 E3 높이 안개(엔진 P7, `render/ModelDraw.h` `heightFog`)는 엔진에 들어갔다. E2·E4·E5·E6은 확인하지 못했다. 에디터 MCP 연결은 `tools/MealKit-MCP`로 있다.

## 1. 지금 파이프라인 (확인한 것)

- 맵: `make_academy_scene.py`가 충돌 박스 + `academy_visual.json` → `make_map_meshes.py`(Blender)가 월드 UV 메시. **박스에서 출발**하는 구조라 결과도 박스.
- 소품·캐릭터: Blender Python 스크립트가 절차 생성(`make_map_props.py`, `make_capsule_character.py`), 외부 팩은 `import_pack.py`.
- 엔진이 이미 해주는 것: glTF 가져올 때 **meshoptimizer로 LOD 2단 자동 생성 + 텍스처 압축**(`ModelCache.h`, `Cooked.h`), 폴더별 예산 경고(`Budget.h`: characters 15k / props 3k / environment 20k, `mealkit.project`의 `budget<kind><item>`로 변경), Blender 애드온(`MealKit/tools/blender-addon/mealkit`)이 같은 예산을 보여줌, 에디터 뷰 모드 Lod·Budget·Features.

→ 바꿀 핵심: **"스크립트로 박스 생성"에서 "아티스트가 만든 메시 + 스크립트는 배치·검사·내보내기만"으로**. 재현성은 원본 `.blend` + 내보내기 스크립트로 지킨다.

## 2. 전문가 도구 세트

| 단계 | 업계 표준 | 무료/저가 대안 (권장 시작점) | FuseTag에서의 판단 |
|---|---|---|---|
| 레퍼런스 보드 | PureRef | PureRef (무료) | 바로 |
| 컨셉·썸네일 | Photoshop, Procreate | **Krita** + ArtCraft(탐색만) | Krita |
| 레벨 블록아웃 | Houdini, UE 모델링, Blender | **Blender** + 엔진 에디터 | Blender (스크립트·MCP 연결됨) |
| 지형 | Gaea, World Machine, Houdini | **Blender Geometry Nodes**, Gaea 무료판(침식만) | GN 먼저, 침식이 부족하면 Gaea |
| 절차 배치·타일 변형 | **Houdini** (Indie 연 $269) | Blender Geometry Nodes | GN. 타일 변형·흩뿌림 규칙이 커지면 Houdini 검토 |
| 하이폴리 스컬프트 | ZBrush | **Blender Sculpt** | Blender. 나무껍질·뿌리·석상에 충분 |
| 리토폴로지 | Maya + Quad Draw, TopoGun | Blender + **Quad Remesher**(약 $110 일회) / 무료 RetopoFlow | Quad Remesher 1순위 유료 |
| UV | RizomUV | Blender UV + UVPackmaster(약 $40) | Blender 먼저 |
| 베이크 | Marmoset Toolbag | Blender Cycles 베이크 | Blender (스크립트화) |
| 텍스처 페인팅 | **Substance 3D Painter** | ArmorPaint(€19), Blender 텍스처 페인트 | 히어로 8종만 Painter면 효과 큼 (결정 4) |
| 절차 재질 | **Substance 3D Designer** | **Material Maker**(무료, 노드) | Material Maker. 타일 재질 12 + 트림 6 |
| 나무 | SpeedTree | Blender GN 나무 / Sapling + 손 스컬프트 | 히어로 나무는 손, 중목은 GN |
| 카드 식생 베이크 | SpeedTree, Houdini | Blender(평면에 베이크) | Blender |
| LOD | Simplygon, InstaLOD | **엔진 자동(meshoptimizer)** + 나무만 수동 카드 LOD | 엔진 자동 |
| 일러스트 | Photoshop, Clip Studio | **Krita** | Krita |
| UI 레이아웃·아이콘 | Figma | Penpot(이미 규칙에 있음), Inkscape | Penpot/Inkscape |
| 버전 관리 | Perforce | **Git LFS**(저장소에 이미 lfs 있음) | `.blend`·`.kra`·하이폴리 LFS |
| GPU 프로파일 | RenderDoc, PIX | RenderDoc(엔진 지원), Tracy(`build.bat Profile`) | 그대로 |

**최소 구성(무료)**: Blender + Krita + Material Maker + PureRef + Git LFS → 이 개편안 전체가 가능하다.
**효과 큰 유료 순서**: Substance 3D Painter → Quad Remesher → Houdini Indie → Marmoset.

## 3. 워크플로우

### 3.1 맵 하나

```
레퍼런스 보드 ─▶ 평면도(moonmire_draft.html) ─▶ Blender 블록아웃(지형 GN + 박스 랜드마크)
      ─▶ export_moonmire.py ─▶ moonmire.scene(충돌·오브젝트) + 높이맵 PNG
      ─▶ check_moonmire_nav.py(데드존·경사·끼임·시야) ─▶ 봇 매치 8 시드 측정
      ─▶ [재미 확인] ─▶ 블록을 아트 메시로 교체(같은 이름 소켓) ─▶ 흩뿌림·조명 ─▶ 캡처 비교
```

- **Blender가 맵 원본**이다: 컬렉션 `col_`(충돌 박스, 숨김), `obj_`(게임 오브젝트 자리: 이름 = 오브젝트 종류, 사용자 속성 = 필드), `art_`(보이는 메시 링크), `scatter_`(밀도 맵). 내보내기 스크립트가 씬 파일로 옮긴다. 지금 `make_academy_scene.py`의 좌표 하드코딩을 대체.
- 블록아웃 단계는 **에셋 없이 2~3일**: 재미가 확인되기 전에는 아트를 만들지 않는다.

### 3.2 에셋 하나 (히어로/큰 구조)

| # | 단계 | 산출물 | 체크 |
|---|---|---|---|
| 1 | 썸네일 3안(실루엣만) | `art/swamp/<id>/thumbs.kra` | 15 m 실루엣 읽힘 |
| 2 | 블록(게임 크기, 충돌 프록시 같이) | `<id>.blend` `block` 컬렉션 | 엔진에 넣어 캐릭터 옆 크기 확인 |
| 3 | 하이폴리 스컬프트 | `_high/<id>_high.blend` | 큰:중:작 = 60:30:10 |
| 4 | 로우/미드폴리(리토폴로지) | `LOD0` 컬렉션 | 예산(04 §1.1) |
| 5 | UV + 트림 시트 배정 | — | 텍셀 밀도 512 px/m(히어로), 256 px/m(일반) |
| 6 | 베이크(노멀·AO·곡률·두께) | `textures/<id>_bake_*.png` | 스크립트 `bake_asset.py` |
| 7 | 텍스처(Painter / Material Maker + Blender) | 알베도·노멀·ORM | 팔레트·채도 규칙 |
| 8 | 버텍스 컬러 마스크(젖음·이끼) | — | 바닥 1.5 m 띠 |
| 9 | 충돌 프록시 `UCX_`/`UBX_` | — | 볼록 조각 ≤ 8 |
| 10 | 내보내기 `export_pack.py` | `assets/models/...glb` | 예산·스케일·원점·이름 자동 검사 |
| 11 | 엔진 확인 | 캡처 3장(Lod·Budget·일반 뷰) | 에디터 뷰 모드 |
| 12 | 미리보기 시트 갱신 | `art/swamp/sheets/` | — |

`export_pack.py`는 `import_pack.py`를 확장: 이름 규칙 검사, 예산 검사(초과 시 실패), `UCX_`/`UBX_`를 충돌 목록 JSON으로 분리, 텍스처 크기 확인, 미리보기 렌더.

### 3.3 일러스트 하나

렌더용 카메라를 맵 `.blend`에 저장 → Cycles 렌더(패스: 빛·그림자·안개 분리) → Krita에서 페인트오버(형태 단순화, 붓 질감, 림 라이트) → 게임용 크기 내보내기. 맵이 바뀌면 같은 카메라로 다시 렌더하고 페인트오버 레이어를 얹는다.

### 3.4 주간 리듬

- 월: 블록·검사 / 화~목: 제작 / 금: 같은 4시점 캡처 비교 + 봇 매치 + 성능 측정을 `docs/VISUAL_OVERHAUL_2026-12-10/LOG.md`에 한 줄씩.

## 4. 엔진 선행 작업 (결정 5)

| # | 작업 | 왜 | 크기 | 위치 |
|---|---|---|---|---|
| E1 | **정적 삼각형 메시 충돌**(Jolt MeshShape, 정적 몸만) | 뿌리·둑·선체 같은 유기적 형태를 박스로 근사하면 끼임·보이지 않는 벽. 지금은 박스·볼록 껍질·높이맵만 | 중간. 결정론: 같은 데이터면 Jolt가 보장, mp_test 확인 | `modules/physics`, 씬 충돌 읽기 |
| E2 | 지형 청크 베이크 텍스처 + 거리 페이드 디테일 노멀 | 03 §3 반복 제거 | 중간 | render 모듈 지형 재질 |
| E3 | 높이 안개 | 수로·분지에 깔리는 안개, 분위기의 핵심 | 작음 | MkRender 안개 계산 |
| E4 | 버텍스 컬러 2층 블렌드(젖음·이끼) | 접합부 자연스럽게, 텍스처 반복 줄임 | 작음~중간 | 재질 옵션(`kMaterial*` 비트 추가) |
| E5 | 큰 메시 드로우 합치기 / 인스턴싱 확인 | 1.5~2.5M 삼각형보다 드로우 콜 수가 먼저 병목 | 측정 후 | render |
| E6 | 예산 값 조정 | 환경 20k → 랜드마크 모듈 40k, 나무 80k | 설정만 | `mealkit.project` `budgetEnvironmentTriangles` |
| (있음) | LOD 자동 생성, 텍스처 압축, 바람 흔들림, 알파 클립, 반사 프로브, 흩뿌림 | — | — | 그대로 사용 |

E1·E3는 1단계(그레이박스) 전에, E2·E4는 3단계(아트) 전에. 엔진 변경은 엔진 CLAUDE.md 절차(모듈 저장소 커밋 → bump).

## 5. 연결하면 좋은 플러그인 (MCP)

| 도구 | 지금 | 쓸 곳 | 비고 |
|---|---|---|---|
| **Blender** | 연결됨 | 블록아웃·지형 GN·베이크·내보내기·미리보기 렌더 자동화의 중심 | 이 개편안의 80%가 여기서 돈다 |
| **ArtCraft** | 연결됨 | 컨셉 썸네일·색 탐색(출하물 X) | |
| **Figma** | 연결됨 (2026-12-10), UI 키트 https://www.figma.com/design/9Kbff8ZGfDu0bE65NUxXok | UI 화면 목업·컴포넌트를 Penpot 대신 쓸 경우 | Penpot을 계속 쓰면 불필요 |
| **Krita** | 연결됨 (2026-12-10) | 일러스트 페인트오버, 레이어 내보내기, 아이콘 정리 | 렌더 → Krita 덧칠 → 내보내기를 한 흐름으로 |
| Houdini / Substance | 레지스트리에 없음 | 도입 시 | 커뮤니티 MCP가 있을 수 있으나 확인 못 함. 도입을 정하면 그때 찾아 연결 |

→ Blender·Krita·Figma·ArtCraft로 시작한다. 유료 도구 도입(결정 4)을 정하면 그 도구의 연결을 요청.

## 6. 폴더

```
art/swamp/
  terrain/       moonmire_terrain.blend, bake_terrain.py
  landmark/ tile/ ia/ prop/ nat/ fol/ sky/ vis/   <id>.blend (분류별)
  _high/         하이폴리 (LFS)
  textures/      Material Maker .ptex, Painter .spp, 베이크 결과
  sheets/        미리보기 시트
  export_pack.py, bake_asset.py, render_sheet.py
  PACK.md
art/maps/        moonmire_draft.html, moonmire.blend(맵 원본), export_moonmire.py, check_moonmire_nav.py
art/illustration/<ID>/
art/reference/   (git 제외)
assets/models/environment/swamp/ ...   assets/textures/swamp/   assets/terrain/
```

`assets/models/environment/`에 두는 이유: 엔진 예산 종류가 폴더로 정해진다(environment = 큰 예산).
