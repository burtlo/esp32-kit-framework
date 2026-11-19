@echo off
rem APP_TITLE: runs esp32-kit-framework's kit tool on this app (kit.cmd help).
set "KIT_PROJECT=%~dp0."
call "KIT_FRAMEWORK_CMD\kit.cmd" %*
