@echo off
title Game Bridge watcher
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0watcher.ps1"
pause
