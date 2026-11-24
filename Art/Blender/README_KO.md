# Blender 원본과 제작 기록

이 채팅에서 제작한 게임 자산의 편집 원본, 개별 GLB, 미리보기, 제작 스크립트와 검수 결과를 보관합니다.

- `Gemdoka_Blender_Models/`: 마법소녀 스타일 기본 자산 49종과 Blender 원본.
- `Madoka_Outfit/`: 마도카 의상 5종, 12개 슬롯/본별 메시, Blender 원본과 검사 기록.
- `Character_Model_Fix/`: 캐릭터 면 겹침 수정 전후의 실제 C++ 투영 비교.
- `Authoring/`: 제작에 사용한 Blender Python 및 C++ 검수 도구의 원본.

게임이 실제로 읽는 자산은 저장소 루트 기준 `BaseProject_SE/SimpleGame/Assets/Gemdoka/`입니다. 이 아카이브의 GLB는 제작 결과 보존용입니다.
현재 게임용 조립 모델 `MG_Player_Modular.glb`는 기존 의상과 마도카 의상 모두를 포함합니다.

제작 도구에는 제작 당시의 `C:/gamesogong/outputs`, `C:/gamesogong/work` 및 로컬 Blender/MSVC 설치 경로가 남아 있습니다. 다른 위치에서 재제작할 때는 해당 경로를 먼저 맞춰야 합니다. 게임 실행용 자산 경로는 프로젝트 내부 상대 경로를 사용합니다.
`.blend1` 백업, ZIP 중복본, 빌드 실행 파일, 컴파일 캐시, 검수용 SQLite 프로필과 대량 로그는 포함하지 않습니다.

## 확인된 검증 범위

Debug/Release 빌드, GLB 55개 검사, 마도카/기존 의상·무기 조합 12,500개 검사, 옷장 관련 56개 검사가 통과했습니다.
`Madoka_Outfit/full_acceptance.json`에는 전체 검수에서 발견한 구형 V6 저장 변환 실패도 그대로 보관했습니다. 전체 검수가 통과한 것으로 해석하면 안 됩니다.
