@echo off
cd /d "%~dp0"
where pythonw >nul 2>nul
if %errorlevel%==0 (
    start "" pythonw tools\demo_gui.py
) else (
    python tools\demo_gui.py
)
