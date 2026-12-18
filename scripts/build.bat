@rem Builds Llama Slate into build\release and deploys the Qt runtime next to LlamaSlate.exe.
@rem Run from anywhere; output stays inside the project folder.
@setlocal
@call "%~dp0env.bat"
@set "ROOT=%~dp0.."
@if not exist "%ROOT%\build" mkdir "%ROOT%\build"
@pushd "%ROOT%\build"
qmake "%ROOT%\LlamaSlate.pro" CONFIG+=release || exit /b 1
jom || exit /b 1
windeployqt --release --qmldir "%ROOT%\qml" --no-translations --no-system-d3d-compiler --no-opengl-sw .\release\LlamaSlate.exe || exit /b 1
@rem The offscreen platform lets selftest.ps1 run the UI invisibly
copy /y "%QTDIR%\plugins\platforms\qoffscreen.dll" .\release\platforms\ >nul || exit /b 1
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0check-deps.ps1" -Release ".\release" || exit /b 1
@popd
@echo Llama Slate build OK: %ROOT%\build\release\LlamaSlate.exe
