@echo off
cd /d "%~dp0"
call Studio.cmd --open Runtime/assets/Forest.level --run Scripts/Forest.txt %*
