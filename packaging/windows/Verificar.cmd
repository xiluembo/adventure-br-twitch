@echo off
title Adventure BR - verificar
cd /d "%~dp0"
bin\advent-twitch.exe --verificar --hud %*
pause
