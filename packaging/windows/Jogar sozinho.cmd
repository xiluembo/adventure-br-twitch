@echo off
title Adventure BR
cd /d "%~dp0"
bin\advent-hud.exe %*
if errorlevel 1 pause
