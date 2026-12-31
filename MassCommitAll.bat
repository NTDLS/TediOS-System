@echo off
REM Used to commit all repositories with the same message, just to ensure it all makes it to Git!

cd /d "%~dp0"

for /d %%R in (..\TightOS-*) do (
    echo === %%R ===
    git -C "%%R" add -A && (git -C "%%R" commit -m "Mass commit to cover changes in all TightOS repositories." & git -C "%%R" push -u origin HEAD)
)

pause
