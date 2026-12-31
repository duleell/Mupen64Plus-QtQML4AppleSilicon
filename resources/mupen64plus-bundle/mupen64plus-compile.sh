#!/bin/bash

set -e

echo "开始编译 mupen64plus for Apple Silicon..."

cd /tmp

mkdir -p mupen64plus-silicon
rm -rf mupen64plus-silicon/{Frameworks,Resources} 2>/dev/null || true
mkdir -p mupen64plus-silicon/Frameworks mupen64plus-silicon/Resources

mkdir -p mupen64plus-compile
cd mupen64plus-compile

# macOS 库专用参数（只用于 shared libraries）
LIBRARY_LDFLAGS="-dynamiclib -framework CoreFoundation -Wl,-install_name,@rpath/\$(@F) -Wl,-rpath,@executable_path/Frameworks"
EXEC_LDFLAGS="-framework CoreFoundation -Wl,-rpath,@executable_path/Frameworks"

# clone（保留原有）
[ ! -d "mupen64plus-core" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-core
[ ! -d "mupen64plus-ui-console" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-ui-console
[ ! -d "mupen64plus-input-sdl" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-input-sdl
[ ! -d "mupen64plus-audio-sdl" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-audio-sdl
[ ! -d "mupen64plus-rsp-cxd4" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-rsp-cxd4
[ ! -d "mupen64plus-rsp-hle" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-rsp-hle
[ ! -d "mupen64plus-video-rice" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-video-rice
[ ! -d "GLideN64" ] && git clone --recursive https://github.com/gonetz/GLideN64
[ ! -d "mupen64plus-rom" ] && git clone --recursive https://github.com/mupen64plus/mupen64plus-rom

# core (shared library)
echo "构建 core..."
cd mupen64plus-core/projects/unix
make clean || true
make all -j8 LDFLAGS="$LIBRARY_LDFLAGS" SHARED="$LIBRARY_LDFLAGS" || { echo "core 失败"; exit 1; }
cp libmupen64plus.dylib ../../../../mupen64plus-silicon/Frameworks/
cp ../../data/*.* ../../../../mupen64plus-silicon/Resources/

# ui-console (executable)
echo "构建 ui-console..."
cd ../../../mupen64plus-ui-console/projects/unix
make clean || true
make all -j8 LDFLAGS="$EXEC_LDFLAGS" || { echo "ui-console 失败"; exit 1; }
cp mupen64plus ../../../../mupen64plus-silicon/

# 其他插件（shared library）
for plugin in input-sdl audio-sdl rsp-cxd4 rsp-hle video-rice; do
    echo "构建 $plugin..."
    cd ../../../mupen64plus-$plugin/projects/unix
    make clean || true
    make all -j8 LDFLAGS="$LIBRARY_LDFLAGS" SHARED="$LIBRARY_LDFLAGS" || { echo "$plugin 失败"; exit 1; }
    cp mupen64plus-$plugin.dylib ../../../../mupen64plus-silicon/Frameworks/
    cp ../../data/*.* ../../../../mupen64plus-silicon/Resources/ 2>/dev/null || true
done

# GLideN64
echo "构建 GLideN64..."
cd ../../../GLideN64/projects/cmake
rm -rf CMakeCache.txt CMakeFiles plugin/Release Makefile cmake_install.cmake || true
cmake -DMUPENPLUSAPI=On \
      -DCMAKE_CXX_FLAGS="-std=c++11" \
      -DCMAKE_INSTALL_RPATH="@executable_path/Frameworks" \
      -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON \
      ../../src/
cmake --build . -j8
cp plugin/Release/mupen64plus-video-GLideN64.dylib ../../../../mupen64plus-silicon/Frameworks/
cp ../../ini/*.* ../../../../mupen64plus-silicon/Resources/

# test ROM
cp ../../../../mupen64plus-compile/mupen64plus-rom/m64p_test_rom.v64 ../../../../mupen64plus-silicon/

echo "编译完成！测试："
cd /tmp/mupen64plus-silicon
chmod +x mupen64plus
codesign --force --deep --sign - mupen64plus
xattr -cr .
./mupen64plus m64p_test_rom.v64
