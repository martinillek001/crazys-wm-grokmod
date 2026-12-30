@echo off
rem Opens the girl editor with the girls of this game. Keep it beside GirlEditor.html and GirlEditor.ps1.
title Editor divek
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0GirlEditor.ps1"
if errorlevel 1 pause
