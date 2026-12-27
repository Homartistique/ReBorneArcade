#!/bin/sh
set -e
x86_64-w64-mingw32-windres app.rc app.o
x86_64-w64-mingw32-gcc -O2 -c core.c -o core.o
L="-O3 -s -static -municode -mwindows -Wall -Wno-misleading-indentation main.cpp core.o app.o -lws2_32 -lwinmm -lgdi32 -ldwmapi -lole32 -loleaut32 -luuid -ladvapi32 -lwinhttp -lbcrypt -lpdh -ldxgi"
x86_64-w64-mingw32-g++ -std=c++17 $L -o ReBorneArcade.exe
mkdir -p test; x86_64-w64-mingw32-g++ -std=c++17 -DTEST $L -o test/Test.exe
