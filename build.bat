@echo off
rem Compile ReBorneArcade.exe avec MinGW-w64 64 bits (gcc, g++ et windres dans le PATH), par exemple via MSYS2.
cd /d "%~dp0"
where g++ >nul 2>nul || (echo g++ est introuvable : installe MinGW-w64, par exemple avec MSYS2. & pause & exit /b 1)
windres app.rc app.o || goto err
gcc -O2 -c core.c -o core.o || goto err
g++ -std=c++17 -O3 -s -static -municode -mwindows -Wall -Wno-misleading-indentation main.cpp core.o app.o -lws2_32 -lwinmm -lgdi32 -ldwmapi -lole32 -loleaut32 -luuid -ladvapi32 -lwinhttp -lbcrypt -lpdh -ldxgi -o ReBorneArcade.exe || goto err
echo.
echo ReBorneArcade.exe est pret. Copie-le a cote de pacman.zip.
pause
exit /b 0
:err
echo La compilation a echoue.
pause
exit /b 1
