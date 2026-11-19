@echo off
rem kit: host tasks for esp32-kit-framework (kit help). Sets up .venv on first use.
setlocal
set "KIT_ROOT=%~dp0"
set "KIT_PY=%KIT_ROOT%.venv\Scripts\python.exe"
if not exist "%KIT_PY%" (
  echo Setting up the host Python in .venv
  python -m venv "%KIT_ROOT%.venv" || exit /b 1
  "%KIT_PY%" -m pip install -q --disable-pip-version-check -r "%KIT_ROOT%requirements.txt" || exit /b 1
)
set "PYTHONPATH=%KIT_ROOT%tools;%PYTHONPATH%"
"%KIT_PY%" -m kitfw %*
exit /b %ERRORLEVEL%
