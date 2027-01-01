@echo off
REM Used to commit all repositories with the same message, which it asks for, just to ensure it all makes it to Git!

REM Be sure you setup a default GitHub credential:
REM git config --global credential.https://github.com.username NTDLS

cd /d "%~dp0"

setlocal
set "MESSAGE="
set /p "MESSAGE=Commit message: "
if not defined MESSAGE (
    echo No message, so nothing was committed.
    pause
    exit /b 1
)

REM git reads the message from a file, so that it can have quotes, ampersands and the like.
set "MESSAGEFILE=%TEMP%\TightOS-commit-%RANDOM%.txt"
setlocal EnableDelayedExpansion
>"!MESSAGEFILE!" echo(!MESSAGE!
endlocal

for /d %%R in (..\TightOS-*) do (
    echo === %%R ===
    git -C "%%R" add -A && (git -C "%%R" commit -F "%MESSAGEFILE%" & git -C "%%R" push -u origin HEAD)
)

del "%MESSAGEFILE%"
pause
