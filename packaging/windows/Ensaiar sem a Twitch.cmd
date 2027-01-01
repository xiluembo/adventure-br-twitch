@echo off
title Adventure BR - ensaio
cd /d "%~dp0"
bin\advent-chatsim.exe --hud --pessoas 8 %*
if errorlevel 1 pause
