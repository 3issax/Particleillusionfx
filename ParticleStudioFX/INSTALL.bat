@echo off
setlocal
set "SRC=%~dp0ParticleStudioFX.ofx.bundle"
set "DST=%CommonProgramFiles%\OFX\Plugins\ParticleStudioFX.ofx.bundle"
if not exist "%SRC%\Contents\Win64\ParticleStudioFX.ofx" (
  echo Could not find the compiled plugin bundle.
  echo Download and extract the ParticleStudioFX-Windows-x64 build artifact first.
  pause
  exit /b 1
)
echo Installing Particle Studio FX to:
echo %DST%
if not exist "%CommonProgramFiles%\OFX\Plugins" mkdir "%CommonProgramFiles%\OFX\Plugins"
robocopy "%SRC%" "%DST%" /E
if errorlevel 8 (
  echo Installation failed. Try right-clicking INSTALL.bat and choosing Run as administrator.
  pause
  exit /b 1
)
echo Installation complete. Restart Vegas Pro 10 and look under Video FX / Particle Studio.
pause
