# 마을 보스 확장 구조와 첫 성소 보스

작성일: 2026-11-29

후속 구현: 현재 12개 마을 보스가 모두 활성화되었다. 전체 명세는 [TOWN_BOSSES_KR.md](TOWN_BOSSES_KR.md)를 참고한다. 이 문서는 첫 성소 보스의 상세 디자인과 시안 기록이다.

## 이번 구현의 범위

사용자가 부른 **별빛성소**는 현재 시작 마을인 **은방울 성소**를 뜻하는 것으로 해석했다. 기존 은방울 성소와 별빛 안식처의 마을 이름, 포탈, 주민 ID는 바꾸지 않는다. 첫 보스 지역의 명칭은 **별빛 성소 · 달무리 정원**, 보스는 **성휘의 파수꾼 루미엘**이다.

현재 12개 마을의 전장과 보스가 모두 활성화되어 있다. 각 지역의 외형·공격 조합·보상은 전체 보스 명세에 정리되어 있다. 기존 종탑 원정과 그림자 종지기는 그대로 유지한다. 루미엘 도전에 튜토리얼 완료나 종탑 공물은 필요 없다.

## 찾아가는 법과 조작

- 은방울 성소의 지도상 남동쪽 **달무리 정원**, 청크 `(2, 2)`에 전장을 배치했다. 청크 크기는 기존과 같은 768이다.
- 실제 게임 화면은 회전한 2.5D 카메라를 사용하므로 성소에서 대체로 화면 아래 방향으로 이동한다. 마을 광장에서 직선 이동 기준 약 11초이며, 출발 위치와 실제 동선에 따라 달라진다.
- 정원 북쪽의 흰색·금색 문에 가까이 가서 **E**로 도전한다. 도전 시작 시 문 안쪽의 빈 바닥으로 한 걸음 이동한다.
- **Space** 마법 공격, **C** 스태미나 달리기, **1** 보유 회복 포션을 사용한다. 기존 자동 조준을 그대로 사용한다.
- 문에서 E를 다시 누르거나 전장 중심 반경 324 밖으로 나가면 도전을 중단한다. 보이지 않는 벽으로 가두지 않는다.
- 사망, 다른 지역 포탈로 이동, 게임을 다시 불러오면 진행 중 전투는 초기화한다. 인벤토리·장비·상점·지도 등 기존 일시정지 창에서는 보스와 공격 예고 시간도 멈춘다.
- 지도는 기존 탐험 공개 규칙을 따른다. 직접 해당 길을 탐험하거나 은방울 성소의 포탈을 활성화해 구역을 공개하면 정원 마커가 나타난다. 정원 마커 자체는 순간이동 포탈이 아니다.

## 보스 외형과 세계관

루미엘은 사람 형태의 노출된 몸이 아닌, 성소를 지키는 **공중 부유 갑옷 수호자**다. 흰색과 옅은 보라의 갑옷, 낡은 금 장식, 짙은 남색 가면, 청록색 눈, 가슴의 장미 수정이 중심이다. 머리에는 일부가 깨진 별 왕관이 있으며, 등 뒤의 수정 날개 판 6개와 별 장식 지팡이가 실루엣을 만든다.

아름다운 성소의 수호자가 오래된 봉인 때문에 방문자를 시험한다는 설정이다. 빛나는 장식은 HDR/Bloom 경로의 발광 값으로 표현하고, 갑옷 전체가 하얗게 번지지 않도록 발광부를 눈·수정·왕관에 한정한다. 2단계에서는 수정 날개가 더 넓어지고 청록색이 장미색·보라색으로 변한다.

디자인 시안은 `Assets/Concepts/LumielBoss.png`에 보관했다. **내장 ImageGen**으로 생성한 컨셉 시트다. 실제 게임 모델은 이 시안을 바탕으로 만든 코드 기반의 입체 픽셀/복셀 메시이며, 시트의 그림을 그대로 붙인 스프라이트나 완성된 Blender 스켈레탈 모델은 아니다. 이후 Blender 에셋으로 교체할 때도 전투 Actor와 저장 구조를 유지할 수 있다.

## 전장 디자인

중심은 청크 로컬 `(384, 384)`, 문은 `(384, 96)`, 도전 시작 위치는 `(384, 160)`이다. 반경 300의 밝은 원형 석재 정원 안에 금색 경계, 안쪽 테두리, 16방 별 모자이크를 배치했다. 바깥에는 꽃과 발광 수정이 있고 북쪽 진입부는 열려 있다.

실제 보스 청크에서는 일반 나무·잔해·건물·약초·일반 몬스터·일반 드롭을 생성하지 않는다. 주민 경로와 목적지에서도 이 청크를 제외한다. 주변 1청크 범위는 일반 몬스터와 사냥터의 생성 위치에서 제외해 원거리 공격이 전투에 섞일 가능성을 줄인다. 주민의 집이나 기존 마을 자체를 주변 범위 전체에서 제거하지는 않는다.

기존 저장의 주민이 새 전장 내부에 서 있다면 불러올 때 본인의 집 문으로 옮긴다. 주민의 신원, 재산, 집, 편지 정보는 유지한다. 전장에서 사망하면 R로 성소에서 부활한다. 후계 NPC와 사망 묘비를 생성하지 않는다. 장비·성장·탐험 및 보스 격파 기록은 유지한다.

## 전투 규칙

전투 시작 시 플레이어의 현재 마법 공격력과 쿨타임으로 보스 최대 체력을 한 번 계산한다.

`최대 체력 = clamp(공격력 / 발사 쿨타임 × 18, 900, 1800)`

전투 중 장비가 바뀌어도 최대 체력은 다시 계산하지 않는다. 중앙에서 부유하며 플레이어를 향해 돌아보고 다음 세 패턴을 순환한다. 바닥 예고가 끝나는 순간에만 피해를 적용한다. 겹치는 별이나 십자 교차점에 있어도 한 패턴당 한 번만 피격된다.

| 패턴 | 1단계: 체력 50% 초과 | 2단계: 체력 50% 이하 | 회피 방법 |
|---|---|---|---|
| 성륜 파동 | 보스 중심 반경 168, 예고 1.25초 | 반경 200, 예고 0.9초 | 원 바깥으로 이동 |
| 낙성 | 시전 시 플레이어 위치와 좌우에 별 3개, 반경 55, 예고 1.4초 | 상하까지 별 5개, 반경 64, 예고 1초 | 예고된 원에서 벗어나기 |
| 별의 십자 | 가로·세로 광선 2개, 길이 584, 폭 46, 예고 1.5초 | 대각선 광선 2개, 폭 60, 예고 1.1초 | 두 광선 사이의 빈 공간으로 이동 |

낙성 위치는 예고를 시작할 때 고정되며 이후 플레이어를 추적하지 않는다. 기본 피해는 `max(14, 최대 체력 × 14%)`, 2단계는 `max(14, 최대 체력 × 19%)`이며 실제 방어 및 피격 감속은 기존 `ReceiveDamage` 경로를 따른다. 피격 후 0.8초의 기존 면역 시간을 적용한다. 패턴 후 대기는 각각 1.5초/1초, 전투 시작 준비 시간은 2.2초다.

화면 위 중앙에는 루미엘 이름, 하나의 보스 체력바, 현재 단계와 회피 안내가 표시된다. 원과 광선은 바닥에 표시되어 공격 판정 영역과 일치한다. 일반 몬스터에게 별도의 보조 체력바를 추가하지 않는다.

## 승리, 재도전과 저장

첫 격파 보상은 **동전 150, 경험치 150, 마법봉 강화 +1**이다. 기존 동전·레벨·강화 상한을 적용한다. 격파 표시와 보상은 같은 월드 저장 트랜잭션에 기록한다. 저장 실패 시 현재 세션에서는 격파 플래그를 유지해 중복 지급을 막고 F8 저장 재시도 안내를 띄운다.

다시 E로 재도전할 수 있고 보스가 사라진 채 끝나지 않는다. 재격파에는 첫 보상을 반복 지급하지 않는다. 격파 기록은 생명이 바뀌어도 유지하는 월드 단위 기록이다.

현재 저장 형식은 일반 부활을 위한 `ASHEN_WORLD_V12`이며 탐험 정보 뒤의 `TOWN_BOSSES_V1 <격파 비트마스크>`를 유지한다. V1~V10에는 이 필드가 없으므로 미격파로 시작한다. 기존 SQLite 저장을 V11로 전환하기 전에 `.pre-town-bosses-v11.sqlite3` 백업을 만든다. 전투의 임시 Actor, 체력, 시전 중 공격은 저장하지 않는다.

## 코드의 역할

| 파일 | 역할 |
|---|---|
| `TownBosses.h/.cpp` | 마을별 전장 등록, 도전 시작·중단, 보상, 격파 기록 읽기/쓰기 |
| `TownBossActors.h/.cpp` | 문 상호작용과 보스 Actor, 세 공격 패턴, 예고와 실제 판정 |
| `TownBossGeometry.h/.cpp` | 고정 카메라에서 면 깊이를 정렬한 2.5D 입체 갑옷·날개·문 메시 |
| `DarkAgeWorld.cpp` | SceneGraph에 Actor 배치, 전장 전용 청크 생성, 일반 생성 제외 |
| `WorldAtlas.cpp`, `WorldSocietyRoutes.cpp`, `WorldSociety.cpp` | 주민과 사냥터의 우회 및 기존 주민 위치 보정 |
| `DarkAgeCombat.cpp`, `ProjectileActor.cpp` | 기존 자동 조준·마법 발사체와 보스 피해 연결 |
| `DarkAgeRenderer.cpp`, `WorldScene.cpp`, `WorldMap.cpp` | 메시 렌더링, 바닥 예고, 보스 HUD와 탐험 지도 마커 |
| `DarkAgeSave.cpp` | 기존 저장 호환, 백업, 보상과 격파의 원자적 저장 |
| `TownBossChecks.cpp` | 기존 명시적 acceptance 실행 경로에 연결한 논리 확인 사례 |

새 종류는 `Kind`의 뒤에 추가해 기존 숫자 식별자를 유지한다. 모든 배치물은 기존 Actor/SceneGraph와 청크 스트리밍을 이용한다. 새 외부 라이브러리는 필요 없다.

## 성능과 로그

- 보스 본체는 후속 애니메이션 변경으로 방향별 기본 메시 8개를 사용한다. 단계·시전·회전 보간은 인스턴스와 셰이더에서 처리한다. 문은 1종이다. 필요한 경우에만 생성하고 기존 디스크/메모리 메시 캐시를 이용한다. 자세한 내용은 [애니메이션 명세](BOSS_ANIMATION_AND_NAMEPLATES_KR.md)를 참고한다.
- 원형 예고는 하나의 단위 원 메시를 모든 반경에서 공유한다. 광선은 고정 방향·폭·길이로 캐시한다. 시간, 플레이어 위치, 예고 진행률을 메시 키에 넣지 않는다.
- 부유, 발광 변화, 색과 투명도, 원 반경은 인스턴스 값으로 전달한다. 매 프레임 보스 메시를 다시 생성하지 않는다.
- 보스는 도전 중 1개만 생성한다. 다른 마을의 미구현 보스를 미리 생성하거나 시뮬레이션하지 않는다.
- 전투 로그: `town_boss_start`, `town_boss_windup`, `town_boss_impact`, `town_boss_phase`, `town_boss_reset`, `town_boss_defeated`. 충돌 영역 진입 여부와 실제 피해 적용 여부를 구분하고, 격파 시 저장 성공 여부도 남긴다.
- 기존 렌더 프로파일러의 메시 생성·캐시·드로콜 집계를 그대로 사용한다. 성능 수치는 실제 빌드 및 플레이 측정 전에는 확정하지 않는다.

## 다른 마을 보스

나머지 11개 지역까지 구현했다. 지역별 이름, 최종 좌표, 세 패턴과 보상은 [전체 보스 명세](TOWN_BOSSES_KR.md)에 정리되어 있다. 장미 장터는 `(3,-6)`, 달빛 호수는 `(6,-7)`, 바람숲은 `(-15,2)`로 전장 좌표를 조정했다. 루미엘의 격파 비트와 첫 보상은 그대로 유지한다.

## 확인 범위와 사용자 실행 항목

이번 작업에서는 소스의 파일 등록, 참조, 저장 버전 조건, 전장 좌표, 고정 메시 키와 변경 파일 정합성을 확인한다. 사용자 요청에 따라 **게임 빌드, 셰이더 컴파일, 게임 실행, 네이티브 acceptance 실행, 게임 화면 검수는 수행하지 않는다.** 디자인 시안은 게임 실행 결과가 아니다.

`TownBossChecks.cpp`에는 전장 일반 스폰 제외, 두 단계·8방향 메시 유한값, 자동 조준, 공격 예고, 일시정지, 전장 이탈·재도전, 첫 보상 중복 방지와 격파 기록 직렬화 사례를 추가했다. 이 사례들은 코드를 추가했을 뿐 아직 실행하지 않았다. 실제 플레이에서는 문 도전, 원/별/십자 판정, 2단계 전환, 죽음·포탈 이동·저장 후 재접속, UI 일시정지를 우선 확인한다.

## 디자인 시안 생성 프롬프트

생성 도구: 내장 ImageGen. 프로젝트 보관 파일: `Assets/Concepts/LumielBoss.png`.

```text
Use case: stylized-concept. Asset type: original boss design sheet for a beautiful 2.5D pixel/voxel magical fantasy RPG, landscape 16:9. Design LUMIEL, a celestial sanctuary guardian, as a compact floating armored golem, not a human person. Fully enclosed ivory and antique gold armor, deep indigo mask and layered angular robe plates, small rose crystal in the breastplate, luminous cyan eyes, an asymmetrical cracked star crown, six angular floating crystal wing plates, and a tall golden staff topped by a small radiant star. Game-readable strong silhouette, approximately twice a chibi player's height, detailed but clean chunky pixel edges and faceted low-poly blocks. Main left 3/4 front full-body view neutral phase with cyan-white light. Middle smaller side/back silhouette views to explain the plate wings and floating robe. Right shows phase two with wider violet/rose crystal wings and a cracked crown, without gore. Bottom right small orthographic overhead arena vignette: pale circular stone garden, star mosaic, rose and white flower borders, broken moon pillars, open entry arch at north, ample empty space for dodging, restrained gold/cyan magic telegraphs: radial pulse, three falling-star circles, cross-shaped beams. Soft cream and pale lavender presentation background, clear visual separation. Beautiful polished pixel-art game concept, precise readable geometry, no photorealism, no anime skin rendering, no humans, no UI buttons, no watermark. Only minimal legible title 'LUMIEL' and small 'I'/'II' phase indicators, no other text.
```
