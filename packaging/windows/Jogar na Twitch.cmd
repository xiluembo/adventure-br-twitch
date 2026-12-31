@echo off
title Adventure BR - Twitch
cd /d "%~dp0"
bin\advent-twitch.exe --hud %*
if errorlevel 1 pause
