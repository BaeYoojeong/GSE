@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /O2 /utf-8 /D NOMINMAX /I GSE\BaseProject_SE\SimpleGame /Fo:work\gemdoka_blender\obj\ /Fe:work\gemdoka_blender\project_character.exe work\gemdoka_blender\project_character.cpp GSE\BaseProject_SE\SimpleGame\GltfModel.cpp GSE\BaseProject_SE\SimpleGame\GltfPose.cpp GSE\BaseProject_SE\SimpleGame\WandPose.cpp GSE\BaseProject_SE\SimpleGame\ItemCatalog.cpp GSE\BaseProject_SE\SimpleGame\Facing.cpp
if errorlevel 1 exit /b 1
work\gemdoka_blender\project_character.exe work\gemdoka_blender\character_before.json
