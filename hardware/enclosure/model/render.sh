#!/bin/zsh
# Render check views of ti81_case.scad to ./renders/ (gitignored). Needs ./boards/ (export_boards.sh).
set -e
HERE=${0:A:h}; cd "$HERE"; mkdir -p renders
OS=/Applications/OpenSCAD.app/Contents/MacOS/OpenSCAD
v() { "$OS" -o "renders/$1.png" --imgsize=1400,1000 --colorscheme=Tomorrow --projection=${3:-p} --camera=$2 "${@:4}" ti81_case.scad 2>&1 | grep -E 'ERROR|WARNING' || true; }
# --camera=translate_x,y,z,rot_x,y,z,dist
v front      0,87,5,0,0,0,330
v iso        0,87,5,55,0,25,360
v back_open  0,87,0,180,0,0,330  o -D show_back_shell=false
v section    0,125,0,90,0,-90,110 o -D section=true -D section_x=-2.5
v section_top 0,150,3,90,0,-90,60 o -D section=true -D section_x=-2.5
v exploded   0,87,0,60,0,30,420  p -D explode=25
ls -la renders
