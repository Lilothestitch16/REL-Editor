#!/bin/sh
# Needs mingw-w64
x86_64-w64-mingw32-windres app.rc -O coff -o app.res && x86_64-w64-mingw32-g++ -std=c++17 -O2 -s -static -municode -mwindows -finput-charset=UTF-8 gui.cpp app.res -o "REL Editor.exe" -lcomctl32 -lcomdlg32 -lgdi32 -lole32 -lshell32 -luxtheme -lopengl32
