@echo off
rem Opens the prompt builder. Keep it beside PromptBuilder.html and PromptBuilder.ps1. Your prompts are in prompty.json here.
title Skladac promptu
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "%~dp0PromptBuilder.ps1"
if errorlevel 1 pause
