# 마법소녀 겜도카 겜기카

**겜소공과 함께하는 마법소녀 육성**

별빛 마법봉을 든 마법소녀가 열두 마을을 여행하며 성장하는 **2.5D 오픈월드 RPG 프로토타입**입니다. 보랏빛 지붕과 꽃나무가 있는 판타지 세계에서 지도를 밝히고, 장비를 모으고, 서로 다른 패턴의 지역 보스에 도전합니다.

![마법소녀 겜도카 겜기카 타이틀 아트](https://raw.githubusercontent.com/BaeYoojeong/GSE/release/BaseProject_SE/SimpleGame/Assets/UI/TitlePixel.png)

*게임에서 사용하는 픽셀 타이틀 아트입니다.*

> **평가·제출용 브랜치는 [release](https://github.com/BaeYoojeong/GSE/tree/release)입니다.** 이 README의 기능·조작·빌드 안내는 `release`를 기준으로 합니다. 후속 개발은 [dev 브랜치](https://github.com/BaeYoojeong/GSE/tree/dev)에서 진행합니다.

## 어떤 게임인가요?

- **마법소녀와 픽셀 판타지**: 사선 카메라, 입체감 있는 캐릭터와 건물, 마법봉 시전·보행 애니메이션을 사용합니다. 타이틀에서 계속하기·처음부터·종료하기를 선택할 수 있습니다.
- **탐험하는 오픈월드**: 지역 전환 없이 이어진 지형을 이동합니다. 주변 지역은 청크로 스트리밍하며, 12개 마을과 각 지역 환경을 배치한 대륙을 중심으로 탐험합니다.
- **발견하는 지도와 포탈**: 걸어간 동선을 따라 지도가 드러납니다. 현장에서 마법 포탈을 활성화하면 해당 구역 전체가 공개되고, 활성 포탈 사이를 지도에서 이동할 수 있습니다.
- **마법 전투와 성장**: 사거리 안의 적을 자동 조준해 공격합니다. 경험치·레벨·강화로 성장하고, 스태미나 달리기와 회복 포션을 활용합니다. 지역별 몬스터 9종과 피격 감속·독 상태가 있습니다.
- **장비와 외형 꾸미기**: 상인에게 마법봉·방어구·음식·회복 물약을 구매합니다. 인벤토리와 옷장에서 아이템을 확인하고, 부위별 장비와 외형을 드래그해 장착할 수 있습니다.
- **생활하는 주민들**: 마을당 30명 기준의 주민과 각자의 집, 고정 가판대 상인을 배치합니다. 주민은 사냥·거래·약탈·이사 등의 행동을 선택하고, 편지와 이동을 통해 소식을 전합니다.
- **지역마다 다른 보스**: 12개 전장에 돌진·급강하·잠복·구르기·선회·회전 숨결 등 서로 다른 대표 패턴을 배정했습니다. 공격 예고와 회복 구간을 읽고 대응하며, 체력 절반 이하에서는 패턴이 강화됩니다.
- **상황에 맞는 음악**: 타이틀·탐험·마을 배경음 3곡, 보스별 테마 12곡, 클릭·메뉴·거래 등 효과음 8종을 포함합니다. 곡은 부드럽게 전환되고 메뉴를 열면 음악이 잦아듭니다.

인벤토리·장비·상점·지도 등 UI를 열면 전투와 월드 시간이 일시정지됩니다. 사망 후에는 `R`로 은방울 성소에서 부활하며, 동일한 캐릭터의 성장·장비·소지품·골드와 모험 진행을 유지합니다.

## 시작해서 해 볼 것

1. **처음부터**를 선택해 은방울 성소에서 시작합니다. 기존 저장이 있으면 **계속하기**로 이어갑니다.
2. 방향키로 이동하고 `Space`로 마법을 사용합니다. `A`를 누르고 있으면 공격 범위를 확인할 수 있습니다.
3. 성소의 포탈을 찾아 `E`로 활성화합니다. 주변을 걸어 다니며 지도를 밝히고, 다음 마을의 포탈도 발견합니다.
4. 상인 NPC에게 `E`로 말을 걸어 장비와 회복 아이템을 구매합니다. `I`로 인벤토리, `U`로 상태·장비·옷장을 엽니다.
5. 각 마을의 보스 전장 북쪽 문에서 `E`로 도전을 시작합니다. 첫 격파 보상과 포탈·탐험 기록은 저장됩니다.

## 열두 마을과 지역 보스

| 마을 | 보스 | 대표 패턴 |
|---|---|---|
| 별빛 안식처 | 밤하늘의 사자 아스테르 | 별갈기 연속 돌진 |
| 장미 장터 | 장미가시 여왕 로잘린 | 가시 왕좌 회전참 |
| 달그림자 나루 | 달물결의 이무기 세이렌 | 물결 굽이 돌진 |
| 푸른별 수림 | 고목의 수호령 엘드란 | 뿔 돌진과 휩쓸기 |
| **은방울 성소 · 시작 지점** | 성휘의 파수꾼 루미엘 | 별자리 순간이동 |
| 자수정 언덕 | 자수정 거인 아메티스 | 거인의 지진 행진 |
| 먼별 초원 | 초원의 천둥날개 그리온 | 천둥날개 급강하 |
| 서리꽃 마을 | 서리꽃 여제 니베아 | 서리 선회 |
| 달빛 호수 | 호수의 달등껍질 셀레네 | 달등껍질 구르기 |
| 붉은모래 마을 | 모래왕 스카라 | 모래 잠복 기습 |
| 바람숲 마을 | 회오리 현자 제피르 | 질풍 횡단 |
| 해오름 항구 | 해오름의 등대룡 아우렐 | 여명의 숨결 |

각 보스는 대표기와 두 보조기를 순환하며, 고유 외형·지역색·전투 음악을 갖습니다. 첫 격파에는 골드·경험치·마법봉 강화 보상이 있고, 이후 재도전할 수 있습니다.

## 조작법

| 입력 | 동작 |
|---|---|
| 방향키 | 이동 |
| `C` + 이동 | 스태미나를 사용해 달리기 |
| `Space` | 사거리 내 자동 조준 마법 공격 |
| `A` 누르고 있기 | 공격 범위 표시 |
| `E` | 대화·상인 거래·포탈 활성화·보스 문 상호작용 |
| `1` 또는 `H` | 보유한 회복 포션 사용 |
| `I` | 인벤토리 |
| `U` | 캐릭터 상태·장비·옷장 |
| 마우스 드래그 | 의상·장비·마법봉을 맞는 슬롯에 장착 |
| 아이템에 마우스 올리기 | 능력치와 설명 확인 |
| `M` | 지도 |
| `Q` | 목표 확인 |
| `V` | 주민 현황 |
| `Tab` | 모험 기록 |
| `P` | PK 모드 전환 |
| `G` | 물자 나누기 |
| `R` | 사망 후 은방울 성소에서 부활 |
| `Esc` | 열린 창 닫기 · 열린 창이 없으면 저장 후 타이틀로 이동 |
| `F8` | 수동 저장 |

**지도 안에서**는 드래그로 이동하고 휠로 확대·축소합니다. `F`는 내 위치, `G`는 전체 보기입니다. 활성 포탈을 클릭하고 이동 버튼 또는 `Enter`로 순간이동합니다. 지도에서 숫자키는 포탈 선택에 사용됩니다.

**음량과 개발용 조작**

| 입력 | 동작 |
|---|---|
| `F11` | 전체 음소거 / 복원 |
| `-` / `+` (`=`) | 배경음 음량 감소 / 증가 |
| `,` / `.` | 효과음 음량 감소 / 증가 |
| `F1`~`F7` | 후처리·Bloom·비넷·가장자리 블러·노출 조절 및 기본값 복원 |
| `F9` | 자산 다시 읽기 |
| `F12` | 개발용 골드 100,000 추가 |

타이틀에서는 방향키·`W`·`S`·`Tab`으로 항목을 선택하고 `Enter`·`Space` 또는 마우스로 실행합니다. 음량 설정은 다음 실행에도 유지됩니다.

## 다운로드와 빌드

현재 지원 환경은 **Windows 10/11**입니다.

| 항목 | 구성 |
|---|---|
| 개발 언어 | C++17 |
| 개발 도구 | Visual Studio 2022 이상, MSVC v143, Windows SDK |
| 필요한 워크로드 | C++를 사용한 데스크톱 개발 |
| 그래픽 | OpenGL 3.3을 지원하는 그래픽 장치·드라이버 |
| 창·입력 | 저장소에 포함된 GLFW 3.5.1 정적 라이브러리 소스 |
| 오디오·저장 | Windows SDK XAudio2, Windows SQLite |
| 빌드 구성 | x64 / Win32, Debug / Release |

### Visual Studio에서 실행

```powershell
git clone --branch release https://github.com/BaeYoojeong/GSE.git
cd GSE
```

1. `BaseProject_SE/SimpleGame.sln`을 엽니다.
2. `SimpleGame`을 시작 프로젝트로 지정하고 `x64`와 `Release` 또는 `Debug`를 선택합니다.
3. 솔루션을 빌드하고 실행합니다.

개발자 PowerShell에서 빌드하려면 다음 명령을 사용합니다.

```powershell
msbuild BaseProject_SE\SimpleGame.sln /m /p:Configuration=Release /p:Platform=x64
```

`Release|x64`의 기본 실행 파일은 `BaseProject_SE/x64/Release/SimpleGame.exe`입니다. 빌드 과정에서 GLFW를 함께 빌드하고, 필요한 GLEW DLL·셰이더·모델·지도·음원·모니터 파일을 출력 폴더로 복사합니다. 실행 파일을 옮길 때는 같은 폴더의 `Assets`, `Shaders`, `Monitor`, `glew32.dll`도 함께 유지합니다.

기본 자산과 음원은 저장소에 포함되어 있어 게임 실행을 위해 Blender나 Python을 설치할 필요가 없습니다. Blender는 자산 제작에, Python + NumPy는 음원 재생성에 사용합니다.

## 저장과 로컬 모니터링

저장과 설정의 기본 위치는 `%LOCALAPPDATA%/AshenInheritance`입니다. 호환성을 위해 기존 폴더 이름을 유지합니다. **처음부터**를 선택하면 기존 저장을 백업한 뒤 새 월드를 시작합니다.

게임을 시작한 뒤 같은 PC의 브라우저에서 `http://127.0.0.1:8765/`를 열면 주민별 상태, 마을 분위기, 몬스터 수, 사냥·거래·약탈·소문 등의 사건을 확인할 수 있습니다. JSON 원문은 `http://127.0.0.1:8765/api/state`로 제공합니다. 서버는 로컬 PC의 루프백 주소를 사용합니다.

| 환경 변수 | 용도 |
|---|---|
| `ASHEN_PROFILE_DIRECTORY` | 저장·설정·프로파일 로그 폴더 지정 |
| `ASHEN_MONITOR_PORT` | 모니터 포트 변경 · `0`은 비활성화 |
| `ASHEN_AUDIO=0` | 오디오 비활성화 |
| `GEMDOKA_USE_BLENDER=0` | 코드 기반 픽셀 모델 선택 |

## 개발 구조와 자산

```text
GSE/
├─ Art/Blender/                  Blender 편집 원본·제작 기록
├─ BaseProject_SE/
│  ├─ SimpleGame.sln             Visual Studio 솔루션
│  └─ SimpleGame/
│     ├─ Assets/                 모델·타이틀·지도·오디오
│     ├─ Dependencies/           GLFW 소스·GLEW 의존성
│     ├─ Shaders/                독립된 .vs / .fs 셰이더
│     ├─ Monitor/                HTML·CSS·JavaScript 모니터
│     ├─ Tools/                  제작·분석 도구
│     └─ *.cpp / *.h             게임·렌더러·시뮬레이션 코드
└─ README.md
```

- 월드 오브젝트는 **Actor / SceneGraph** 구조로 관리합니다.
- 렌더러는 메시 메모리·파일 캐시와 배치·인스턴싱을 사용하며, HDR·Bloom·비넷을 후처리합니다.
- 원거리 주민 시뮬레이션, 포즈 생성, 오디오 작업을 별도 작업자로 처리합니다.
- 프레임별 draw call·메시 생성·업로드 등 성능 분석 정보를 로그에 기록합니다.
- 게임용 Blender 자산은 `BaseProject_SE/SimpleGame/Assets/Gemdoka/`, 편집 원본과 제작 기록은 `Art/Blender/`에 있습니다. 로더 설정은 `Assets/모델.txt`, 역할·애니메이션 계약은 `Assets/Gemdoka/RUNTIME_CONTRACT.md`를 따릅니다.

## 상세 문서

게임 실행 시 기존 모델로 제작한 **22초 오프닝 시네마틱**이 먼저 재생됩니다. 우상단 건너뛰기 버튼 또는 Esc·Space·Enter로 타이틀에 바로 진입할 수 있습니다. [영상·조작·원본 제작 안내](BaseProject_SE/SimpleGame/OPENING_CINEMATIC_20261207_KR.md)

교수님 평가 항목인 **연속 오픈월드·NPC 상호작용에 따른 상황 변화·필수 모니터링**의 구현과 시연 방법은 [요구사항 대응과 시연 안내](BaseProject_SE/SimpleGame/PROFESSOR_REQUIREMENTS_20261201_KR.md)에 정리했습니다. 게임에서 월드에 들어간 뒤 같은 PC의 브라우저로 `http://127.0.0.1:8765/`에 접속하면 NPC 위치 지도, 마을 환경 변화, 상호작용과 전령·이사를 실시간으로 관측할 수 있습니다.

| 내용 | 문서 |
|---|---|
| 열두 마을·탐험 안개·포탈 | [탐험 월드](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/ATLAS_WORLD_KR.md) |
| 지도 표시·렌더링 선명도 | [지도와 해상도](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/MAP_DISPLAY_CLARITY_KR.md) |
| 스태미나·지역 몬스터·포션 | [필드 전투](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/FIELD_COMBAT_KR.md) |
| 보스별 전장·보상 | [지역 보스](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/TOWN_BOSSES_KR.md) |
| 돌진·급강하·잠복 등 전투 패턴 | [보스 패턴](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/BOSS_COMBAT_VARIETY_KR.md) |
| 장비·외형·마법봉 섹션 | [상점과 옷장](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/ITEM_SECTIONS_AND_DEBUG_GOLD_KR.md) |
| UI를 열었을 때의 정지 | [메뉴 일시정지](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/MENU_PAUSE_KR.md) |
| 일반 부활·현재 이름표 정책 | [부활과 이름표](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/RESPAWN_AND_MERCHANT_LABELS_KR.md) |
| 배경음·보스 음악·효과음 | [오디오 시스템](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/AUDIO_SYSTEM_KR.md) |
| Blender 모델 연결 | [자산 통합](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/GEMDOKA_BLENDER_INTEGRATION_KR.md) · [편집 원본](https://github.com/BaeYoojeong/GSE/blob/release/Art/Blender/README_KO.md) |
| 프레임 로그·캐시·작업자 | [성능 구조](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/FRAME_OPTIMIZATION_20261127_KR.txt) |
| HTML·JSON 상태 모니터 | [모니터링](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/MONITORING_KR.md) |
| 다른 PC에서의 라이브러리 구성 | [GLFW 의존성](https://github.com/BaeYoojeong/GSE/blob/release/BaseProject_SE/SimpleGame/Dependencies/GLFW/README_KR.md) |

현재 개발 중인 프로토타입입니다. 기능 설명은 소스 구현을 기준으로 하며, 실제 화면·음향·난이도·프레임 성능은 실행 환경에서 확인합니다. 세부 문서의 작성 시점이 다르므로 변경일이 최신인 후속 문서를 우선합니다.

README 갱신: **2026-12-01**.
