# 작은 별빛의 시작 · 원본 오프닝

`Opening.blend`는 기존 게임 GLB를 조합한 편집 원본이다. 생성 도구는 이 폴더 위치를 기준으로 저장소의 `BaseProject_SE/SimpleGame/Assets/Gemdoka/GLB`와 오리지널 오디오를 참조한다. Blender가 없는 PC에서도 완성된 게임 영상은 재생할 수 있다.

Blender 5.2.2 LTS에서 확인한 재생성 명령:

```powershell
& 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe' --background --factory-startup --python '.\Art\Blender\Opening_Cinematic\create_opening.py' -- --render --work 'C:\OpeningRenderWork'
```

장면을 먼저 확인하려면 `--render --work ...` 대신 `--preview 'C:\OpeningPreview.png' --preview-frame 350`을 사용한다. 재생성은 원본 blend와 `Assets/Cinematics`의 결과를 갱신한다. 작업 폴더의 무음 중간 MP4는 게임에 포함하지 않는다. Blender의 원본 GLB와 카메라·조명·포탈 애니메이션을 사용했으며 외부 영상은 사용하지 않았다.
