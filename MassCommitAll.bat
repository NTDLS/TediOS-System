@echo off
REM Used to commit all repositories with the same message, just to ensure it all makes it to Git!

REM Be sure you setup a default GitHub credential:
REM git config --global credential.https://github.com.username NTDLS

cd /d "%~dp0"

for /d %%R in (..\TightOS-*) do (
    echo === %%R ===
    git -C "%%R" add -A && (git -C "%%R" commit -m "Mass commit to cover changes in all TightOS repositories." & git -C "%%R" push -u origin HEAD)
)

pause
