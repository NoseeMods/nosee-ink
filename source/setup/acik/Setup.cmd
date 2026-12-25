@echo off
rem Starts setup.py, the open Python version of the Nosee Ink setup. Everything it needs stays in this folder.
setlocal
cd /d "%~dp0"
title Nosee Ink setup
if not exist setup.py goto unpack
set "ENV=%~dp0.venv"
if exist "%ENV%\ready.txt" goto start

rem Python 3.12 to 3.14: the py launcher first, then python from the PATH
set "PY="
for %%V in (3.12 3.13 3.14) do if not defined PY py -%%V -c "pass" >nul 2>nul && set "PY=py -%%V"
if not defined PY python -c "import sys; sys.exit(not (3,12) <= sys.version_info[:2] <= (3,14))" >nul 2>nul && set "PY=python"
if not defined PY goto nopython

echo The setup needs two Python packages: numpy and Pillow.
echo They are downloaded from pypi.org into the folder .venv beside this file.
echo Your own Python stays as it is.
echo.
if /i not "%~1"=="--install" if /i not "%~1"=="--uninstall" pause
echo.
if exist "%ENV%" rmdir /s /q "%ENV%"
%PY% -m venv "%ENV%" || goto failed
"%ENV%\Scripts\python.exe" -m pip install --disable-pip-version-check --only-binary :all: -r requirements.txt || goto failed
echo ok> "%ENV%\ready.txt"
echo.

:start
"%ENV%\Scripts\python.exe" setup.py %*
exit /b %errorlevel%

:nopython
echo Python was not found. Install Python 3.12 (64-bit) from https://www.python.org/downloads/ and start this file again.
goto stop
:failed
echo.
echo The packages could not be prepared. Check your internet connection and start this file again.
goto stop
:unpack
echo setup.py is missing. Unpack the whole zip first, then start this file from there.
:stop
echo.
pause
exit /b 1
