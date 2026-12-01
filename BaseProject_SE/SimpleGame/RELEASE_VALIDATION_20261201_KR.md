# 2026-12-01 릴리스 빌드·실행 검증

기존 release(`8d97c2d`)의 main/dev 통합 상태를 기반으로 실제 빌드와 게임 검사를 수행했다. 발견한 전투·저장 오류를 수정했고, 네 빌드 구성에서 각각 8,333개 자체 검사를 통과했다. 상세 수치와 검증 대상 소스 해시는 [JSON 결과](RELEASE_VALIDATION_20261201.json)에 기록했다.

## 수정한 문제

1. **몬스터 사거리 밖에서 주민에게 피해가 들어가는 문제**: 주민이 자신의 공격 사거리 안에 들어왔다는 이유만으로 근접 몬스터가 반격했다. 반격에도 해당 몬스터의 실제 사거리 조건을 적용했다. 사거리 밖에서는 피해가 없고, 안에서는 기존 반격이 유지되는 회귀 검사를 추가했다.
2. **정상적인 월드 저장 데이터의 로드 실패**: 원거리 몬스터의 공격 준비 시간과 재사용 대기 시간을 합친 타이머가 기존 저장 로더 상한인 2초를 넘을 수 있었다. 실제 몬스터 프로필의 최대값으로 검증 범위를 계산한다. 모든 프로필 타이머의 저장·복원 및 비정상 60초 타이머 거부를 검사한다. 저장 포맷은 유지한다.
3. **검증 코드의 오래된 가정**: 상인 테스트의 마을 인덱스를 현재 월드에 맞추고, 자체 검사 월드 시드를 `20261201`로 고정했다. 창 크기 검사에서 현재와 같은 크기를 요청하던 문제를 고쳐 실제 크기 변경과 콜백을 확인한다.
4. **타이틀·UI·오디오 통합 검증 추가**: `--presentation-smoke`로 실제 렌더러와 게임 입력 어댑터를 통해 새 게임, 메뉴, 저장, 이어하기, 종료를 검사한다. 효과음이 실제 XAudio2 음성에 전달됐을 때 `audio_cue` 진단 이벤트를 남긴다.

## 빌드 및 자체 검사

Windows, MSVC v143(14.44.35207), Windows SDK 10.0.26100.0, C++17 환경이다. 별도 worktree에서 x64/x86, Debug/Release를 각각 빌드했다. 솔루션의 `x86`은 프로젝트의 `Win32` 구성에 대응한다.

| 구성 | 컴파일 경고 / 오류 | 자체 검사 통과 | 배포 파일 검증 |
| --- | --- | --- | --- |
| x64-Release | 0 / 0 | 8,333 / 8,333 | 98개 일치 |
| x64-Debug | 0 / 0 | 8,333 / 8,333 | 98개 일치 |
| x86-Release | 0 / 0 | 8,333 / 8,333 | 98개 일치 |
| x86-Debug | 0 / 0 | 8,333 / 8,333 | 98개 일치 |

배포 검증은 각 실행 폴더의 모델·오디오·셰이더·타이틀·지도·모니터 파일과 아키텍처에 맞는 GLEW DLL을 원본과 SHA-256으로 비교했다. GLFW는 저장소에 포함된 소스에서 빌드된다. 빌드 산출물이나 테스트 프로필 자체는 커밋하지 않는다.

수정 소스 커밋은 `2a340a6`이다. 검증 후 기존 `dev` 작업 폴더에도 같은 소스를 반영하고 `C:\gamesogong\GSE\BaseProject_SE\x64\Release\SimpleGame.exe`를 클린 빌드했다. 이 일반 실행 경로에서도 실제 화면 통합 검사 25개를 다시 통과했다. JSON의 소스 해시는 줄바꿈을 LF로 정규화한 SHA-256이다.

## 그래픽·UI·오디오

- OpenGL/GLFW 창 검사 **34/34 통과**: 입력 해제, 포커스, 메뉴 일시 정지, 좌표 변환, 실제 창 크기 변경(1280×720 → 1100×680)을 확인했다.
- 실제 화면 통합 검사 **25/25 통과**: 타이틀, 새 게임, 인벤토리, U 상태창·옷장, 지도, 저장 후 타이틀, 이어하기, 종료를 확인했다. 메뉴를 열었을 때 월드 시간이 정지하고 닫으면 재개된다.
- 타이틀·마을 BGM 전환, F11 음소거/복원, 음악/효과음 볼륨 조절, 결정·열기·닫기 효과음의 실제 XAudio2 제출을 확인했다. 확인한 효과음 시작 이벤트는 6건이고, 에셋/음성/장치 오류는 없었다.
- 타이틀·월드·인벤토리·상태창·지도·이어하기 타이틀의 실제 프레임을 파일로 캡처했다. 타이틀·상태창·지도·월드 이미지를 직접 확인했다.

데스크톱 자동화 도구의 창 상태 조회가 `unknown or expired node_repl continuation` 오류로 동작하지 않아 OS 마우스·키보드로 조작한 수동 검증은 완료하지 않았다. 대신 게임 내부 입력 어댑터를 사용하는 실제 렌더링 검사를 실행했다. 오디오 확인은 장치 초기화와 재생 제출 기준이며 마이크 녹음이나 청취 판정은 아니다.

## 성능 측정

NVIDIA GeForce RTX 5060/PCIe/SSE2, OpenGL 4.6.0 NVIDIA 610.88, 숨김 창 1280×720, VSync 해제, 실시간 월드/백그라운드 작업 활성화 조건이다. 준비 120프레임 후 1,800프레임을 측정했다. 전투·저장 수정 후 측정했으며, 이후 추가한 타이틀/UI 검증 전용 코드와 오디오 진단 로깅은 이 측정에 포함하지 않는다.

| 항목 | 결과 |
| --- | --- |
| CPU 프레임 평균 | 2.387 ms |
| CPU 프레임 p95 / p99 | 5.035 / 7.037 ms |
| CPU 프레임 최대 | 12.888 ms |
| GPU 평균 / p95 | 0.283 / 0.560 ms |
| Draw call 평균 / p95 | 92.68 / 110 |
| 16.67 ms 초과 프레임 | 0 / 1800 |
| OpenGL 오류 | 0 |

이 수치는 해당 PC와 시나리오의 결과이며 모든 환경·플레이 상황의 프레임 속도를 보장하지 않는다.

## 재현 방법

저장소 루트의 PowerShell에서 실행한다. MSBuild 경로는 설치된 Visual Studio에 맞춘다. 아래 각 검사 인자의 디렉터리는 **절대 경로이며 아직 존재하지 않아야 한다**. 기존 플레이어 저장 데이터는 사용하지 않는다.

```powershell
& 'C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe' '.\BaseProject_SE\SimpleGame.sln' /m:1 /nr:false /p:Configuration=Release /p:Platform=x64
$env:ASHEN_MONITOR_PORT = '0'
$env:ASHEN_PROFILE_CONSOLE_EVERY = '0'
& '.\BaseProject_SE\x64\Release\SimpleGame.exe' --self-test 'C:\GemdokaValidation\native-new'
& '.\BaseProject_SE\x64\Release\SimpleGame.exe' --window-smoke 'C:\GemdokaValidation\window-new'
& '.\BaseProject_SE\x64\Release\SimpleGame.exe' --presentation-smoke 'C:\GemdokaValidation\presentation-new'
& '.\BaseProject_SE\x64\Release\SimpleGame.exe' --benchmark-world 'C:\GemdokaValidation\world-new'
```

생성되는 `acceptance.json`, `window_smoke.json`, `presentation_smoke.json`, `framework_benchmark.json`이 각 검사 결과다. 테스트가 생성한 DB·캐시·로그는 지정한 새 폴더 안에 격리된다. 검증은 위 범위를 대상으로 수행했으며 전체 게임에 잠재 오류가 전혀 없다는 의미는 아니다.
