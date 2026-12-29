#!/bin/bash
# sc.sh folder file extra...
cd "$1"; f=$2; shift 2
case $f in vs*) t=vertex;; cs*) t=compute;; *) t=fragment;; esac
../../bgfx.cmake/bin/shaderc.exe -f $f.sc -o dxbc/$f.bin --type $t --platform windows -p s_5_0 -i ../../../ThirdParty/bgfx/src --varyingdef varying.def.sc "$@" >../$f.log 2>&1 || echo FAIL $f
