#!/bin/zsh
# 編譯並打包成 方嶼.app，之後直接對它按兩下就能玩
#
#   ./build.sh          編譯＋打包
#   ./build.sh test     另外執行自動測試
#   ./build.sh icon     重新繪製 App 圖示
set -e
cd "${0:A:h}"

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build -j "$(sysctl -n hw.ncpu)"

if [[ "$1" == icon || ! -f packaging/AppIcon.icns ]]; then
  set_dir=build/AppIcon.iconset
  rm -rf "$set_dir" && mkdir -p "$set_dir"
  build/fangyu_icon build/icon.png
  for size in 16 32 128 256 512; do
    sips -z $size $size build/icon.png --out "$set_dir/icon_${size}x${size}.png" > /dev/null
    sips -z $((size * 2)) $((size * 2)) build/icon.png --out "$set_dir/icon_${size}x${size}@2x.png" > /dev/null
  done
  iconutil -c icns "$set_dir" -o packaging/AppIcon.icns
fi

[[ "$1" == test ]] && build/fangyu_tests

app="方嶼.app"
rm -rf "$app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp build/fangyu "$app/Contents/MacOS/fangyu"
cp packaging/Info.plist "$app/Contents/Info.plist"
cp packaging/AppIcon.icns "$app/Contents/Resources/AppIcon.icns"
strip -x "$app/Contents/MacOS/fangyu"
codesign --force --sign - "$app"
echo "完成：$PWD/$app"
